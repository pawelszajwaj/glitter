#pragma once

#include <juce_opengl/juce_opengl.h>

#include "core/KeyboardState.h"
#include "BloomEffect.h"
#include "DriftClock.h"
#include "DynamicsFollower.h"
#include "FrameAllocationCounter.h"
#include "KeyboardLayout.h"
#include "QuadBatch.h"
#include "RenderLayer.h"
#include "RenderSettings.h"
#include "Setup.h"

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
    draw the layers back to front:
      - scene layers (background, note trails, particles...) are drawn into the bloom
        buffer, then the glow is added (BloomEffect) and the result goes to the screen;
      - the keyboard is drawn sharp on top, without glow, then the setup's overlay layers.
    With bloom off in RenderSettings, the scene layers draw straight to the screen.

    Note colours: FrameContext::noteColours holds every note's colour from the theme. With
    velocity colouring it follows each key's latest strike; with drift colouring (V-009) a
    struck note takes the drift colour of that moment and keeps it until it is struck again
    (notes never struck yet follow the drift). DriftClock moves the drift on each frame,
    a little faster in loud passages; FrameContext::driftColour is the colour now.

    Setups (V-001): which scene / overlay layers exist and their parameters come from the
    current Setup (setSetup()); the keyboard is always there, and a setup's "keyboard" entry
    (V-006) only sets its parameters or hides it. Layers are created through
    LayerRegistry, so adding a layer type needs no change here.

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

    /** Switches to a setup from the next frame on: its layers, their parameters, its theme
        and look settings (not vsync). Any thread (normally the message thread).

        New layers are created here, on the calling thread; the GL thread only swaps them in
        at the start of a frame. Layers of the same type as before are kept (with their live
        trails / sparks) and just get the new parameters, so switching between setups that
        share layer types allocates nothing on the GL thread. Unknown layer types are logged
        and skipped. A log line confirms when the switch has happened. */
    void setSetup (const Setup& setup);

    /** The name of the setup last passed to setSetup(). Any thread. */
    juce::String getSetupName() const;

    /** Frames per second, measured over the last half second. Any thread. */
    float getFramesPerSecond() const noexcept { return framesPerSecond.load (std::memory_order_relaxed); }

private:
    struct LiveLayer
    {
        juce::String typeId;
        std::unique_ptr<RenderLayer> layer;
    };

    using LayerStack = std::vector<LiveLayer>;

    /** A setup, ready to be swapped in by the GL thread: built by setSetup(), then handed
        back (holding the layers that went out) to be freed off the GL thread. */
    struct PreparedSetup
    {
        struct Slot
        {
            juce::String typeId;
            bool overlay = false;
            LayerParams params;
            std::unique_ptr<RenderLayer> fresh;   // used if no layer of this type can be kept
        };

        juce::String name;
        std::vector<Slot> slots;
        LayerParams keyboardParams;   // V-006: the "keyboard" entry's, or the defaults
        bool keyboardVisible = true;
        LayerStack scene, overlay;   // reserved; swapped with the live stacks
    };

    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;

    void timerCallback() override;

    void applyPendingSettings();
    void installSetup (PreparedSetup&);
    void freeRetiredSetup();
    void updateNoteColours() noexcept;
    void updateDrift (double deltaTime) noexcept;
    void updateDynamics (double deltaTime) noexcept;
    void logDynamics (double now);
    Rgba getRestingColour() const noexcept;
    void updateLayout (float width, float height, float scale);
    void drawLayers (const LayerStack&, const FrameContext&);
    void drawLayer (RenderLayer&, const FrameContext&);
    void updateFrameRate (double now);
    void reportAllocations (double now);

    juce::OpenGLContext context;
    NoteEventQueue& queue;

    // Settings handed over from other threads; the GL thread copies them when changed.
    mutable juce::SpinLock settingsLock;
    RenderSettings pendingSettings;
    std::atomic<bool> settingsChanged { true };
    std::atomic<int> pendingKeyRange { -1 };   // (lowest << 8) | highest, -1 = no change
    std::unique_ptr<PreparedSetup> pendingSetup;   // under settingsLock
    juce::String pendingSetupName;                 // under settingsLock

    // Setups the GL thread has swapped out, freed on the message thread (timer).
    juce::SpinLock retiredLock;
    std::unique_ptr<PreparedSetup> retiredSetup;   // under retiredLock
    std::atomic<bool> setupInstalled { false };
    std::atomic<float> setupSwitchMs { 0.0f };     // GL time spent swapping it in

    // GL thread only:
    RenderSettings settings;
    int swapInterval = -1;    // what the context was last set to; -1 = not yet
    std::array<Rgba, KeyboardLayout::numNotes> noteColours {};   // from settings.theme
    std::array<std::uint32_t, KeyboardLayout::numNotes> seenPressCount {};   // to spot new strikes
    std::array<bool, KeyboardLayout::numNotes> struckThisFrame {};
    DriftClock driftClock;            // V-009
    Rgba driftColour;                 // FrameContext::driftColour
    bool driftColouring = false;      // noteColours hold drift strike colours
    float struckVelocity = 0.0f;      // sum of this frame's strike velocities (updateDrift)
    DynamicsFollower dynamics;        // V-013: FrameContext::loudness / pedal
    KeyboardState keyboard;
    KeyboardLayout layout;
    QuadBatch quads;
    LayerStack sceneLayers;     // back to front, drawn into the bloom buffer (they glow)
    std::unique_ptr<RenderLayer> keyboardLayer;   // always there, sharp, above the scene
    bool keyboardVisible = true;                  // V-006: a setup's "keyboard" entry can hide it
    LayerStack overlayLayers;   // the setup's overlay layers, sharp, above the keyboard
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
    bool logDynamicsEnabled = false;   // GLITTER_LOG_DYNAMICS=1: loudness to the log every second
    double dynamicsLogStart = 0.0;
   #endif

    std::atomic<float> framesPerSecond { 0.0f };

    bool debugVSyncKeyWasDown = false;   // message thread, Debug only
    bool debugThemeKeyWasDown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Renderer)
};
} // namespace glitter::render
