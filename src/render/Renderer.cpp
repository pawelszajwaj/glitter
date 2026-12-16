#include "Renderer.h"

#include "BloomEffect.h"
#include "BuiltInSetups.h"
#include "KeyboardLayer.h"
#include "LayerRegistry.h"
#include "core/NoteEventQueue.h"

namespace glitter::render
{
using namespace juce::gl;

namespace
{
constexpr float whiteKeyAspect = 6.0f;          // white key height / width
constexpr float maxKeyboardHeightRatio = 0.25f; // of the window height
} // namespace

Renderer::Renderer (NoteEventQueue& q)
    : queue (q)
{
    keyboardLayer = std::make_unique<KeyboardLayer>();
    setSetup (BuiltInSetups::getDefault());   // the app replaces it with the saved one

   #if JUCE_DEBUG
    // Debug aid for measuring without touching the keyboard: GLITTER_VSYNC=0 starts uncapped.
    if (juce::SystemStats::getEnvironmentVariable ("GLITTER_VSYNC", {}) == "0")
        pendingSettings.vsync = false;

    // ...and GLITTER_THEME=<name> starts with that built-in theme.
    const auto themeName = juce::SystemStats::getEnvironmentVariable ("GLITTER_THEME", {});

    if (themeName.isNotEmpty())
        pendingSettings.theme = Theme::getBuiltInTheme (themeName);

    // GLITTER_LOG_DYNAMICS=1 logs the dynamics follower (V-013) every second.
    logDynamicsEnabled = juce::SystemStats::getEnvironmentVariable ("GLITTER_LOG_DYNAMICS", {}) == "1";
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

    startTimer (50);   // frees swapped-out setups, logs switches; Debug: polls the hotkeys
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

void Renderer::setKeyRange (int lowestNote, int highestNote)
{
    const bool valid = lowestNote >= 0 && highestNote < KeyboardLayout::numNotes && lowestNote < highestNote
                       && ! KeyboardLayout::isBlackKey (lowestNote) && ! KeyboardLayout::isBlackKey (highestNote);

    if (! valid)
    {
        jassertfalse;
        return;
    }

    pendingKeyRange.store ((lowestNote << 8) | highestNote, std::memory_order_release);
}

//==============================================================================
void Renderer::setSetup (const Setup& setup)
{
    auto prepared = std::make_unique<PreparedSetup>();
    prepared->name = setup.name;
    int numScene = 0, numOverlay = 0;

    // V-006: the keyboard is not a stacked layer; a "keyboard" entry only configures it.
    // Without one it gets the defaults, so every setup sets the keyboard's whole look.
    {
        const SetupLayer* keyboardEntry = nullptr;

        for (const auto& entry : setup.layers)
            if (entry.type == KeyboardLayer::typeId && keyboardEntry == nullptr)
                keyboardEntry = &entry;

        prepared->keyboardParams = LayerParams::resolve (KeyboardLayer::getParamSpecs(),
                                                         keyboardEntry != nullptr ? keyboardEntry->params : juce::NamedValueSet{});
        prepared->keyboardVisible = keyboardEntry == nullptr || keyboardEntry->enabled;
    }

    for (const auto& entry : setup.layers)
    {
        if (! entry.enabled || entry.type == KeyboardLayer::typeId)
            continue;

        const auto* type = LayerRegistry::getInstance().find (entry.type);

        if (type == nullptr)
        {
            juce::Logger::writeToLog ("Renderer: setup '" + setup.name + "': unknown layer type '" + entry.type + "', skipped");
            continue;
        }

        PreparedSetup::Slot slot;
        slot.typeId = type->id;
        slot.overlay = entry.overlay;
        slot.params = LayerParams::resolve (type->params, entry.params);
        slot.fresh.reset (type->create());

        if (slot.fresh == nullptr)
            continue;

        ++(slot.overlay ? numOverlay : numScene);
        prepared->slots.push_back (std::move (slot));
    }

    prepared->scene.reserve (static_cast<size_t> (numScene));
    prepared->overlay.reserve (static_cast<size_t> (numOverlay));

    juce::Logger::writeToLog ("Renderer: setup '" + setup.name + "' queued: " + juce::String (numScene) + " scene + "
                              + juce::String (numOverlay) + " overlay layers");

    {
        const juce::SpinLock::ScopedLockType lock (settingsLock);
        setup.applyTo (pendingSettings);
        pendingSetupName = setup.name;
        std::swap (pendingSetup, prepared);   // a setup still pending is replaced...
    }

    settingsChanged.store (true, std::memory_order_release);
}   // ...and freed here, outside the lock

juce::String Renderer::getSetupName() const
{
    const juce::SpinLock::ScopedLockType lock (settingsLock);
    return pendingSetupName;
}

void Renderer::installSetup (PreparedSetup& p)
{
    // GL thread, start of a frame. Keep a live layer of the same type where there is one
    // (with its state), else take the fresh one. No allocation: the new stacks were
    // reserved by setSetup(), and everything here only moves pointers.
    keyboardLayer->applyParams (p.keyboardParams);
    keyboardVisible = p.keyboardVisible;

    for (auto& slot : p.slots)
    {
        auto& live = slot.overlay ? overlayLayers : sceneLayers;
        LiveLayer layer;

        for (auto& old : live)
        {
            if (old.layer != nullptr && old.typeId == slot.typeId)
            {
                layer = std::move (old);
                break;
            }
        }

        if (layer.layer == nullptr)
        {
            layer.typeId = slot.typeId;
            layer.layer = std::move (slot.fresh);
            layer.layer->contextCreated (context);
        }

        layer.layer->applyParams (slot.params);
        (slot.overlay ? p.overlay : p.scene).push_back (std::move (layer));
    }

    // Layers that were not kept go out with `p`: free their GL resources now.
    for (auto* stack : { &sceneLayers, &overlayLayers })
        for (auto& old : *stack)
            if (old.layer != nullptr)
                old.layer->contextClosing();

    std::swap (sceneLayers, p.scene);
    std::swap (overlayLayers, p.overlay);
}

void Renderer::freeRetiredSetup()
{
    std::unique_ptr<PreparedSetup> retired;

    {
        const juce::SpinLock::ScopedLockType lock (retiredLock);
        std::swap (retired, retiredSetup);
    }

    if (retired == nullptr)
        return;

    if (setupInstalled.exchange (false))
        juce::Logger::writeToLog ("Renderer: setup '" + retired->name + "' now showing ("
                                  + juce::String (setupSwitchMs.load(), 2) + " ms to swap in on the GL thread)");
}   // retired layers and stacks freed here, on the message thread

void Renderer::timerCallback()
{
    freeRetiredSetup();

   #if JUCE_DEBUG
    // Debug-only hotkeys: F8 toggles VSync, F7 cycles the built-in themes. Polled so they
    // work whatever has keyboard focus; ignored while another app is in front.
    const bool front = juce::Process::isForegroundProcess();
    const bool f8 = front && juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::F8Key);
    const bool f7 = front && juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::F7Key);

    if (f8 && ! debugVSyncKeyWasDown)
    {
        auto s = getSettings();
        s.vsync = ! s.vsync;
        setSettings (s);
        juce::Logger::writeToLog (juce::String ("Renderer: VSync ") + (s.vsync ? "on" : "off") + " (F8)");
    }

    if (f7 && ! debugThemeKeyWasDown)
    {
        auto s = getSettings();
        const auto themes = Theme::getBuiltInThemes();
        size_t next = 0;

        for (size_t i = 0; i < themes.size(); ++i)
            if (themes[i].name == s.theme.name)
                next = (i + 1) % themes.size();

        s.theme = themes[next];
        setSettings (s);
        juce::Logger::writeToLog ("Renderer: theme " + s.theme.name + " (F7)");
    }

    debugVSyncKeyWasDown = f8;
    debugThemeKeyWasDown = f7;
   #endif
}

//==============================================================================
void Renderer::newOpenGLContextCreated()
{
    swapInterval = -1;           // re-apply VSync to the new context
    settingsChanged.store (true);

    quads.create (context);

    bloom.create (context);

    keyboardLayer->contextCreated (context);

    for (auto* stack : { &sceneLayers, &overlayLayers })
        for (auto& live : *stack)
            live.layer->contextCreated (context);

    lastFrameTime = fpsWindowStart = getEventClockSeconds();
    fpsFrameCount = 0;
}

void Renderer::openGLContextClosing()
{
    keyboardLayer->contextClosing();

    for (auto* stack : { &sceneLayers, &overlayLayers })
        for (auto& live : *stack)
            live.layer->contextClosing();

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

    updateDrift (deltaTime);   // V-009: drift clock, strike colours
    updateDynamics (deltaTime);   // V-013: loudness + pedal for the layers

    if (settings.theme.isVelocityDependent())
        updateNoteColours();   // velocity colouring (V-002): follows each key's latest strike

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

    const FrameContext frame { keyboard, layout, quads, { 0.0f, 0.0f, width, height }, scale, now, deltaTime,
                               settings, noteColours, driftColour,
                               dynamics.getLoudness(), dynamics.getPedal() };
    const auto& theme = settings.theme;
    const auto& bg = theme.backgroundBottom;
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
        // V-013: with bloomReact, quiet passages glow less and loud ones more (x0.5–1.5).
        const float react = juce::jlimit (0.0f, 1.0f, settings.bloomReact);
        const float swell = 1.0f + react * (dynamics.getLoudness() - 0.5f);
        bloom.finish ((GLuint) targetFramebuffer,
                      theme.bloomIntensity * juce::jlimit (0.0f, 2.0f, settings.bloomAmount) * swell,
                      theme.bloomThreshold, juce::jlimit (0.0f, RenderSettings::maxBloomRadius, settings.bloomRadius),
                      juce::jlimit (0.0f, 1.0f, settings.bloomCompression));
        glViewport (viewport[0], viewport[1], viewport[2], viewport[3]);
    }

    // Overlay (the keyboard, then the setup's overlay layers): sharp, on top, no glow.
    glEnable (GL_BLEND);

    if (keyboardVisible)
        drawLayer (*keyboardLayer, frame);

    drawLayers (overlayLayers, frame);

    updateFrameRate (now);

   #if JUCE_DEBUG
    allocationCounter.endFrame();
    reportAllocations (now);
    logDynamics (now);
   #endif
}

void Renderer::drawLayers (const LayerStack& stack, const FrameContext& frame)
{
    glEnable (GL_BLEND);

    for (auto& live : stack)
        drawLayer (*live.layer, frame);
}

void Renderer::drawLayer (RenderLayer& layer, const FrameContext& frame)
{
    glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    layer.render (frame);
    quads.flush();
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

    if (settings.theme.colouring == Theme::NoteColouring::drift)
        juce::Logger::writeToLog ("Renderer: drift step " + juce::String (driftClock.getStep(), 2) + " of "
                                  + juce::String (settings.theme.getDriftLoopSteps()) + ", colour #"
                                  + juce::Colour::fromFloatRGBA (driftColour.r, driftColour.g, driftColour.b, 1.0f).toDisplayString (false)
                                  + ", speed x" + juce::String (driftClock.getSpeed (settings.theme), 2));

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
        std::unique_ptr<PreparedSetup> setup;

        {
            const juce::SpinLock::ScopedLockType lock (settingsLock);
            settings = pendingSettings;
            std::swap (setup, pendingSetup);
        }

        updateNoteColours();

        if (setup != nullptr)
        {
            const auto start = juce::Time::getHighResolutionTicks();
            installSetup (*setup);
            setupSwitchMs.store ((float) (juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - start) * 1000.0));
            setupInstalled.store (true);

            // Hand the swapped-out layers to the message thread to free.
            {
                const juce::SpinLock::ScopedLockType lock (retiredLock);
                std::swap (setup, retiredSetup);
            }
            // `setup` is now an older retired one the timer had not freed yet (rare), or null.
        }
    }

    const auto range = pendingKeyRange.exchange (-1, std::memory_order_acquire);

    if (range >= 0)
    {
        layout.setRange (range >> 8, range & 0xff);
        lastWidth = 0.0f;   // re-layout: the key height depends on how many keys there are
        updateNoteColours();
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

Rgba Renderer::getRestingColour() const noexcept
{
    if (settings.theme.colouring == Theme::NoteColouring::drift)
        return driftClock.getColour (settings.theme);

    const int lo = layout.getLowestNote(), hi = layout.getHighestNote();
    return settings.theme.getNoteColour ((lo + hi) / 2, lo, hi);
}

void Renderer::updateNoteColours() noexcept
{
    driftColour = getRestingColour();

    if (settings.theme.colouring == Theme::NoteColouring::drift)
    {
        // Notes keep the colour of their strike across edits of a drift theme; switching
        // into drift starts every note on the current colour.
        for (int n = 0; n < KeyboardLayout::numNotes; ++n)
            if (! driftColouring || keyboard.getKey (n).pressCount == 0)
                noteColours[static_cast<size_t> (n)] = driftColour;

        driftColouring = true;
        return;
    }

    driftColouring = false;
    const int lo = layout.getLowestNote(), hi = layout.getHighestNote();

    for (int n = 0; n < KeyboardLayout::numNotes; ++n)
    {
        const auto& key = keyboard.getKey (n);
        const auto velocity = key.pressCount > 0 ? key.velocity : Theme::typicalVelocity;
        noteColours[static_cast<size_t> (n)] = settings.theme.getNoteColour (n, lo, hi, velocity);
    }
}

void Renderer::updateDrift (double deltaTime) noexcept
{
    // New strikes since the last frame (any colouring: they also drive the drift speed and
    // the dynamics follower).
    struckVelocity = 0.0f;

    for (size_t n = 0; n < seenPressCount.size(); ++n)
    {
        const auto& key = keyboard.getKey ((int) n);
        struckThisFrame[n] = key.pressCount != seenPressCount[n];

        if (struckThisFrame[n])
        {
            seenPressCount[n] = key.pressCount;
            struckVelocity += key.velocity;
        }
    }

    driftClock.advance (settings.theme, deltaTime, struckVelocity);

    if (settings.theme.colouring != Theme::NoteColouring::drift)
        return;

    driftColour = driftClock.getColour (settings.theme);

    // A struck note takes the colour of this moment and keeps it; notes not played yet
    // follow the drift.
    for (size_t n = 0; n < noteColours.size(); ++n)
        if (struckThisFrame[n] || keyboard.getKey ((int) n).pressCount == 0)
            noteColours[n] = driftColour;
}

void Renderer::updateDynamics (double deltaTime) noexcept
{
    float soundingVelocity = 0.0f;

    for (int n = 0; n < KeyboardLayout::numNotes; ++n)
    {
        const auto& key = keyboard.getKey (n);

        if (key.isSounding())
            soundingVelocity += key.velocity;
    }

    dynamics.update (deltaTime, struckVelocity, soundingVelocity, keyboard.isPedalDown());
}

void Renderer::logDynamics (double now)
{
   #if JUCE_DEBUG
    if (! logDynamicsEnabled)
        return;

    if (dynamicsLogStart == 0.0)
        dynamicsLogStart = now;

    if (now - dynamicsLogStart < 1.0)
        return;

    dynamicsLogStart = now;
    juce::Logger::writeToLog ("Renderer: dynamics loudness " + juce::String (dynamics.getLoudness(), 2)
                              + " (target " + juce::String (dynamics.getTarget(), 2) + "), pedal "
                              + juce::String (dynamics.getPedal(), 2) + ", sounding "
                              + juce::String (keyboard.getNumSounding()));
   #else
    juce::ignoreUnused (now);
   #endif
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
