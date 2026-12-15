#include "Renderer.h"

#include "KeyboardLayer.h"
#include "core/NoteEventQueue.h"

namespace glitter::render
{
using namespace juce::gl;

namespace
{
constexpr Rgba backgroundColour { 0.043f, 0.051f, 0.071f, 1.0f };
constexpr float whiteKeyAspect = 6.0f;          // white key height / width
constexpr float maxKeyboardHeightRatio = 0.25f; // of the window height
} // namespace

Renderer::Renderer (NoteEventQueue& q)
    : queue (q)
{
    layers.push_back (std::make_unique<KeyboardLayer>());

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
}

void Renderer::detach()
{
    context.detach();
}

//==============================================================================
void Renderer::newOpenGLContextCreated()
{
    context.setSwapInterval (1); // vsync

    quads.create (context);

    for (auto& layer : layers)
        layer->contextCreated (context);

    lastFrameTime = fpsWindowStart = getEventClockSeconds();
    fpsFrameCount = 0;
}

void Renderer::openGLContextClosing()
{
    for (auto& layer : layers)
        layer->contextClosing();

    quads.release();
}

void Renderer::renderOpenGL()
{
    const auto now = getEventClockSeconds();
    const auto deltaTime = juce::jlimit (0.0, 0.25, now - lastFrameTime);
    lastFrameTime = now;

    keyboard.drain (queue);

    // JUCE sets the viewport to the target's size in physical pixels before this call.
    GLint viewport[4] = {};
    glGetIntegerv (GL_VIEWPORT, viewport);
    const auto width = (float) viewport[2];
    const auto height = (float) viewport[3];
    const auto scale = (float) context.getRenderingScale();

    updateLayout (width, height, scale);

    glClearColor (backgroundColour.r, backgroundColour.g, backgroundColour.b, 1.0f);
    glClear (GL_COLOR_BUFFER_BIT);
    glDisable (GL_DEPTH_TEST);
    glEnable (GL_BLEND);
    glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    quads.setViewSize (width, height);

    const FrameContext frame { keyboard, layout, quads, { 0.0f, 0.0f, width, height }, scale, now, deltaTime };

    for (auto& layer : layers)
    {
        layer->render (frame);
        quads.flush();
    }

    updateFrameRate (now);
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
