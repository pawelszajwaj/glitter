#pragma once

#include <juce_opengl/juce_opengl.h>

#include "core/KeyboardState.h"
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
    draw the layers back to front. The default stack is just KeyboardLayer; note trails,
    particles, etc. (B-001+) are added as further RenderLayers in the constructor.

    Frame pacing: JUCE's GL thread renders continuously; the swap interval decides the rate.
    VSync on (default) follows the monitor's refresh rate, VSync off is uncapped. Layers get
    the real time since the previous frame (FrameContext::deltaTime), never a frame count.

    attachTo()/detach() on the message thread. Detach before the queue is destroyed.
    Debug builds: F8 toggles VSync (only while Glitter is the foreground app); the
    environment variable GLITTER_VSYNC=0 starts with VSync off.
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

    /** Frames per second, measured over the last half second. Any thread. */
    float getFramesPerSecond() const noexcept { return framesPerSecond.load (std::memory_order_relaxed); }

private:
    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;

    void timerCallback() override;

    void applyPendingSettings();
    void updateLayout (float width, float height, float scale);
    void updateFrameRate (double now);
    void reportAllocations (double now);

    juce::OpenGLContext context;
    NoteEventQueue& queue;

    // Settings handed over from other threads; the GL thread copies them when changed.
    mutable juce::SpinLock settingsLock;
    RenderSettings pendingSettings;
    std::atomic<bool> settingsChanged { true };

    // GL thread only:
    RenderSettings settings;
    int swapInterval = -1;    // what the context was last set to; -1 = not yet
    KeyboardState keyboard;
    KeyboardLayout layout;
    QuadBatch quads;
    std::vector<std::unique_ptr<RenderLayer>> layers;   // back to front; fixed after construction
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

    bool debugToggleKeyWasDown = false;   // message thread, Debug only

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Renderer)
};
} // namespace glitter::render
