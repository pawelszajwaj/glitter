#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "app/AppOptions.h"
#include "app/AppSettings.h"
#include "app/KeyRange.h"
#include "app/OverlayComponent.h"
#include "audio/AudioEngine.h" // Lane A
#include "core/NoteEventQueue.h"
#include "core/NoteSource.h"
#include "midi/MidiDevicePicker.h"
#include "midi/MidiThru.h"
#include "render/Renderer.h"

namespace glitter
{
namespace midi { class MidiInputSource; }
class SettingsWindow;

// Root component of the main window: owns the note queue, the active note source and the
// OpenGL renderer that draws into this component, plus the app shell around it
// (fullscreen, FPS overlay, settings button, hotkeys).
//
// Hotkeys: F11 fullscreen on/off, Esc leaves fullscreen, F3 FPS on/off, Ctrl+, settings.
// Right-click (or the gear) opens a menu with the same options. Every setting is saved in
// AppSettings and restored at the next launch.
class MainComponent final : public juce::Component,
                            private juce::KeyListener,
                            private juce::Timer
{
public:
    explicit MainComponent (const AppOptions& options);
    ~MainComponent() override;

    AppSettings& getSettings() noexcept         { return settings; }

    /** The settings window (C-002). */
    void openSettings();
    void closeSettings();

    /** The MIDI input; nullptr in --demo mode. */
    midi::MidiInputSource* getMidiInput() noexcept   { return midiInput; }
    bool isDemoMode() const noexcept                 { return demoMode; }

    /** Chooses the MIDI input device (both fields empty = Auto) and saves the choice. */
    void setMidiInputDevice (const midi::MidiDeviceEntry& device);
    midi::MidiDeviceEntry getChosenMidiInput();

    /** MIDI thru (C-004): forward the input to an output port. Saved. */
    void setMidiThru (bool enabled, const midi::MidiDeviceEntry& output);
    midi::MidiThru& getMidiThru() noexcept           { return midiThru; }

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
    void applyFullscreen (bool shouldBeFullscreen);
    std::unique_ptr<juce::Component> createAudioSettings();
    std::unique_ptr<juce::Component> createVisualsSettings();

    AppSettings settings;          // first: everything below may read it while constructing
    const bool demoMode;

    midi::MidiThru midiThru;       // before noteSource: must outlive the MIDI input

    NoteEventQueue noteQueue;      // -> renderer (GL thread is the consumer)
    NoteFanout noteFanout;         // what the note source pushes into; feeds noteQueue (+ audio, A-002)
    render::Renderer renderer { noteQueue };
    audio::AudioEngine audioEngine;           // Lane A: host mode (device + plugin), a note sink
    std::unique_ptr<NoteSource> noteSource;   // MIDI input, or DemoNoteSource with --demo
    midi::MidiInputSource* midiInput = nullptr; // = noteSource when it is the MIDI input

    KeyRange keyRange;
    bool showFps = false;
    bool fullscreenRestorePending = false;     // restore saved fullscreen once on screen
    bool settingsPending = false;              // --settings: open once on screen

    std::unique_ptr<SettingsWindow> settingsWindow;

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
