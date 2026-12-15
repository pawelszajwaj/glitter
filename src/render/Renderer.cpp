#include "Renderer.h"

#include "BloomEffect.h"
#include "KeyboardLayer.h"
#include "NoteTrailLayer.h"
#include "ParticleLayer.h"
#include "core/NoteEventQueue.h"

namespace glitter::render
{
using namespace juce::gl;

namespace
{
constexpr Rgba backgroundColour { 0.043f, 0.051f, 0.071f, 1.0f };
constexpr float whiteKeyAspect = 6.0f;          // white key height / width
constexpr float maxKeyboardHeightRatio = 0.25f; // of the window height
constexpr float bloomThreshold = 0.45f;         // brightness where glow starts (soft knee below)
constexpr float bloomIntensity = 0.9f;          // at RenderSettings::bloomAmount 1
} // namespace

Renderer::Renderer (NoteEventQueue& q)
    : queue (q)
{
    sceneLayers.push_back (std::make_unique<NoteTrailLayer>());
    sceneLayers.push_back (std::make_unique<ParticleLayer>());
    overlayLayers.push_back (std::make_unique<KeyboardLayer>());

   #if JUCE_DEBUG
    // Debug aid for measuring without touching the keyboard: GLITTER_VSYNC=0 starts uncapped.
    if (juce::SystemStats::getEnvironmentVariable ("GLITTER_VSYNC", {}) == "0")
        pendingSettings.vsync = false;
   #endif

    context.setRenderer (this);
    context.setPreferredVersion ({ 3, 2 });
    context.setComponentPaintingEnabled (false);
    context.setContinuousRepainting (true);
}

Renderer::~Renderer()
{
    detach();
}

void Renderer::attachTo (juce::Component& target)
{
    context.attachTo (target);

   #if JUCE_DEBUG
    startTimer (50);   // polls the debug hotkey
   #endif
}

void Renderer::detach()
{
    stopTimer();
    context.detach();
}

void Renderer::setSettings (const RenderSettings& newSettings)
{
    {
        const juce::SpinLock::ScopedLockType lock (settingsLock);
        pendingSettings = newSettings;
    }

    settingsChanged.store (true, std::memory_order_release);
}

RenderSettings Renderer::getSettings() const
{
    const juce::SpinLock::ScopedLockType lock (settingsLock);
    return pendingSettings;
}

void Renderer::timerCallback()
{
    // Debug-only hotkey: F8 toggles VSync. Polled so it works whatever has keyboard focus;
    // ignored while another app is in front.
    const bool down = juce::Process::isForegroundProcess()
                      && juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::F8Key);

    if (down && ! debugToggleKeyWasDown)
    {
        auto s = getSettings();
        s.vsync = ! s.vsync;
        setSettings (s);
        juce::Logger::writeToLog (juce::String ("Renderer: VSync ") + (s.vsync ? "on" : "off") + " (F8)");
    }

    debugToggleKeyWasDown = down;
}

//==============================================================================
void Renderer::newOpenGLContextCreated()
{
    swapInterval = -1;           // re-apply VSync to the new context
    settingsChanged.store (true);

    quads.create (context);

    bloom.create (context);

    for (auto* stack : { &sceneLayers, &overlayLayers })
        for (auto& layer : *stack)
            layer->contextCreated (context);

    lastFrameTime = fpsWindowStart = getEventClockSeconds();
    fpsFrameCount = 0;
}

void Renderer::openGLContextClosing()
{
    for (auto* stack : { &sceneLayers, &overlayLayers })
        for (auto& layer : *stack)
            layer->contextClosing();

    bloom.release();
    quads.release();
}

void Renderer::renderOpenGL()
{
   #if JUCE_DEBUG
    allocationCounter.beginFrame();
   #endif

    const auto now = getEventClockSeconds();
    const auto deltaTime = juce::jlimit (0.0, 0.25, now - lastFrameTime);
    lastFrameTime = now;

    applyPendingSettings();
    keyboard.drain (queue);

    // JUCE sets the viewport to the target's size in physical pixels, and binds the
    // framebuffer to draw into, before this call.
    GLint viewport[4] = {};
    glGetIntegerv (GL_VIEWPORT, viewport);
    GLint targetFramebuffer = 0;
    glGetIntegerv (GL_FRAMEBUFFER_BINDING, &targetFramebuffer);

    const auto width = (float) viewport[2];
    const auto height = (float) viewport[3];
    const auto scale = (float) context.getRenderingScale();

    updateLayout (width, height, scale);

    glDisable (GL_DEPTH_TEST);
    quads.setViewSize (width, height);

    const FrameContext frame { keyboard, layout, quads, { 0.0f, 0.0f, width, height }, scale, now, deltaTime, settings };
    const auto& bg = backgroundColour;
    const bool useBloom = settings.bloom && settings.bloomAmount > 0.0f && bloom.isReady()
                          && viewport[2] > 0 && viewport[3] > 0;

    // Scene (glows): into the bloom buffer, or straight to the screen if bloom is off.
    if (useBloom)
    {
        bloom.beginScene (viewport[2], viewport[3], bg.r, bg.g, bg.b);
    }
    else
    {
        glClearColor (bg.r, bg.g, bg.b, 1.0f);
        glClear (GL_COLOR_BUFFER_BIT);
    }

    drawLayers (sceneLayers, frame);

    if (useBloom)
    {
        bloom.finish ((GLuint) targetFramebuffer, bloomIntensity * juce::jlimit (0.0f, 2.0f, settings.bloomAmount),
                      bloomThreshold);
        glViewport (viewport[0], viewport[1], viewport[2], viewport[3]);
    }

    // Overlay (the keyboard): sharp, on top, no glow.
    drawLayers (overlayLayers, frame);

    updateFrameRate (now);

   #if JUCE_DEBUG
    allocationCounter.endFrame();
    reportAllocations (now);
   #endif
}

void Renderer::drawLayers (const LayerStack& stack, const FrameContext& frame)
{
    glEnable (GL_BLEND);

    for (auto& layer : stack)
    {
        glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        layer->render (frame);
        quads.flush();
    }
}

void Renderer::reportAllocations (double now)
{
   #if JUCE_DEBUG
    ++allocationReportFrames;

    if (allocationReportStart == 0.0)
        allocationReportStart = now;

    if (now - allocationReportStart < 5.0 || ! FrameAllocationCounter::isAvailable())
        return;

    const auto count = allocationCounter.takeCount();
    juce::Logger::writeToLog ("Renderer: " + juce::String (count) + " heap allocations in "
                              + juce::String (allocationReportFrames) + " frames, "
                              + juce::String (getFramesPerSecond(), 1) + " fps");
    allocationReportStart = now;
    allocationReportFrames = 0;
   #else
    juce::ignoreUnused (now);
   #endif
}

void Renderer::applyPendingSettings()
{
    if (settingsChanged.exchange (false, std::memory_order_acquire))
    {
        const juce::SpinLock::ScopedLockType lock (settingsLock);
        settings = pendingSettings;
    }

    // 1 = wait for one vertical blank per frame: the frame rate follows the monitor's
    // refresh rate, whatever it is. 0 = present immediately, uncapped.
    const int wanted = settings.vsync ? 1 : 0;

    if (wanted != swapInterval)
    {
        const bool ok = context.setSwapInterval (wanted);
        swapInterval = wanted;
        juce::ignoreUnused (ok);
       #if JUCE_DEBUG
        juce::Logger::writeToLog ("Renderer: swap interval " + juce::String (wanted) + (ok ? "" : " (refused by driver)")
                                  + ", now " + juce::String (context.getSwapInterval()));
       #endif
    }
}

void Renderer::updateLayout (float width, float height, float scale)
{
    if (width == lastWidth && height == lastHeight && scale == lastScale)
        return;

    lastWidth = width;
    lastHeight = height;
    lastScale = scale;

    int numWhite = 0;
    for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
        if (! KeyboardLayout::isBlackKey (n))
            ++numWhite;

    const auto keyHeight = std::round (juce::jmin (width / (float) juce::jmax (1, numWhite) * whiteKeyAspect,
                                                   height * maxKeyboardHeightRatio));
    layout.setBounds ({ 0.0f, height - keyHeight, width, keyHeight });
}

void Renderer::updateFrameRate (double now)
{
    ++fpsFrameCount;
    const auto elapsed = now - fpsWindowStart;

    if (elapsed >= 0.5)
    {
        framesPerSecond.store ((float) (fpsFrameCount / elapsed), std::memory_order_relaxed);
        fpsFrameCount = 0;
        fpsWindowStart = now;
    }
}
} // namespace glitter::render
