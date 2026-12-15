#pragma once

#include <juce_opengl/juce_opengl.h>

#include "core/KeyboardState.h"
#include "BloomEffect.h"
#include "FrameAllocationCounter.h"
#include "KeyboardLayout.h"
#include "QuadBatch.h"
#include "RenderLayer.h"
#include "RenderSettings.h"

#include <atomic>
#include <vector>

namespace glitter
{
class NoteEventQueue;
}

namespace glitter::render
{
/** Owns the OpenGL context and draws Glitter, continuously, on JUCE's GL thread.

    Each frame: drain the NoteEventQueue into KeyboardState (the GL thread is the queue's
    consumer and KeyboardState's only user), lay out the keyboard along the bottom, then
    draw the layers back to front, in two stacks set up in the constructor:
      - scene layers (note trails, particles) are drawn into the bloom buffer, then the
        glow is added (BloomEffect) and the result goes to the screen;
      - overlay layers (the keyboard) are drawn sharp on top, without glow.
    With bloom off in RenderSettings, the scene layers draw straight to the screen.

    Frame pacing: JUCE's GL thread renders continuously; the swap interval decides the rate.
    VSync on (default) follows the monitor's refresh rate, VSync off is uncapped. Layers get
    the real time since the previous frame (FrameContext::deltaTime), never a frame count.

    attachTo()/detach() on the message thread. Detach before the queue is destroyed.
    Debug builds: F8 toggles VSync, F7 cycles the built-in themes (only while Glitter is
    the foreground app); environment variables GLITTER_VSYNC=0 and GLITTER_THEME=<name>
    set the starting values, for testing without key presses.
*/
class Renderer final : private juce::OpenGLRenderer,
                       private juce::Timer
{
public:
    explicit Renderer (NoteEventQueue& queue);
    ~Renderer() override;

    void attachTo (juce::Component& target);
    void detach();

    /** Applies new settings from the next frame on. Any thread (normally the message thread). */
    void setSettings (const RenderSettings& newSettings);

    /** The settings last passed to setSettings(). Any thread. */
    RenderSettings getSettings() const;

    /** Sets which keys are drawn, from the next frame on. Both ends must be white keys, e.g.
        88 keys = 21..108, 76 = 28..103, 61 = 36..96; anything else is ignored. Any thread. */
    void setKeyRange (int lowestNote, int highestNote);

    /** Frames per second, measured over the last half second. Any thread. */
    float getFramesPerSecond() const noexcept { return framesPerSecond.load (std::memory_order_relaxed); }

private:
    using LayerStack = std::vector<std::unique_ptr<RenderLayer>>;

    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;

    void timerCallback() override;

    void applyPendingSettings();
    void updateNoteColours() noexcept;
    void updateLayout (float width, float height, float scale);
    void drawLayers (const LayerStack&, const FrameContext&);
    void updateFrameRate (double now);
    void reportAllocations (double now);

    juce::OpenGLContext context;
    NoteEventQueue& queue;

    // Settings handed over from other threads; the GL thread copies them when changed.
    mutable juce::SpinLock settingsLock;
    RenderSettings pendingSettings;
    std::atomic<bool> settingsChanged { true };
    std::atomic<int> pendingKeyRange { -1 };   // (lowest << 8) | highest, -1 = no change

    // GL thread only:
    RenderSettings settings;
    int swapInterval = -1;    // what the context was last set to; -1 = not yet
    std::array<Rgba, KeyboardLayout::numNotes> noteColours {};   // from settings.theme
    KeyboardState keyboard;
    KeyboardLayout layout;
    QuadBatch quads;
    LayerStack sceneLayers;     // back to front, drawn into the bloom buffer (they glow)
    LayerStack overlayLayers;   // back to front, drawn sharp on top (the keyboard)
    BloomEffect bloom;
    float lastWidth = 0.0f, lastHeight = 0.0f, lastScale = 0.0f;
    double lastFrameTime = 0.0;
    double fpsWindowStart = 0.0;
    int fpsFrameCount = 0;

   #if JUCE_DEBUG
    // Debug check of the no-allocation rule: heap allocations made while drawing frames,
    // written to the debug log every few seconds.
    FrameAllocationCounter allocationCounter;
    double allocationReportStart = 0.0;
    int allocationReportFrames = 0;
   #endif

    std::atomic<float> framesPerSecond { 0.0f };

    bool debugVSyncKeyWasDown = false;   // message thread, Debug only
    bool debugThemeKeyWasDown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Renderer)
};
} // namespace glitter::render
