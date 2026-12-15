#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "app/AppOptions.h"
#include "app/KeyRange.h"
#include "app/OverlayComponent.h"
#include "core/NoteEventQueue.h"
#include "core/NoteSource.h"
#include "render/Renderer.h"

namespace glitter
{
// Root component of the main window: owns the note queue, the active note source and the
// OpenGL renderer that draws into this component, plus the app shell around it
// (fullscreen, FPS overlay, settings button, hotkeys).
//
// Hotkeys: F11 fullscreen on/off, Esc leaves fullscreen, F3 FPS on/off. Right-click opens a
// menu with the same options.
class MainComponent final : public juce::Component,
                            private juce::KeyListener,
                            private juce::Timer
{
public:
    explicit MainComponent (const AppOptions& options);
    ~MainComponent() override;

    /** Borderless fullscreen on the current monitor (kiosk mode), for OBS capture. */
    void setFullscreen (bool shouldBeFullscreen);
    bool isFullscreen() const;

    void setShowFps (bool shouldShow);
    bool isShowingFps() const noexcept          { return showFps; }

    void setKeyRange (KeyRange newRange);
    KeyRange getKeyRange() const noexcept       { return keyRange; }

    void mouseDown (const juce::MouseEvent&) override;
    void parentHierarchyChanged() override;

private:
    // Hotkeys are taken from a KeyListener on the top-level window, so they work whatever
    // has keyboard focus inside it.
    using juce::Component::keyPressed;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;

    void timerCallback() override;
    void updateOverlays();
    void showMenu();

    NoteEventQueue noteQueue;      // -> renderer (GL thread is the consumer)
    NoteFanout noteFanout;         // what the note source pushes into; feeds noteQueue (+ audio, A-002)
    render::Renderer renderer { noteQueue };
    std::unique_ptr<NoteSource> noteSource;   // MIDI input, or DemoNoteSource with --demo

    KeyRange keyRange;
    bool showFps = false;

    OverlayComponent fpsOverlay { OverlayComponent::Kind::text };
    OverlayComponent gearOverlay { OverlayComponent::Kind::gearButton };
    juce::Component::SafePointer<juce::Component> keyWindow;   // where the KeyListener is attached
    juce::Point<float> lastMousePosition;
    double lastMouseMoveTime = 0.0;

    static constexpr int overlayTimerHz = 4;
    static constexpr double gearHideDelaySeconds = 2.5;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace glitter
