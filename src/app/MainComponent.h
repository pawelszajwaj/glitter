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
#include "render/SetupLibrary.h" // V-001

namespace glitter
{
namespace midi { class MidiInputSource; }
class SettingsWindow;
class SetupEditorWindow;      // V-006
class SetupEditorComponent;   // V-006
class EditorScript;           // V-006

// Root component of the main window: owns the note queue, the active note source and the
// OpenGL renderer that draws into this component, plus the app shell around it
// (fullscreen, FPS overlay, settings button, hotkeys).
//
// Hotkeys: F11 fullscreen on/off, Esc leaves fullscreen, F3 FPS on/off, Ctrl+, settings,
// F6 / Shift+F6 next / previous visual setup in the current group, Ctrl+F6 next group (V-020,
// keys in SetupShortcuts.h), F5 reload setups from disk (V-001),
// Ctrl+E edit the visual setup (V-006).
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

    // Visual setups (V-001): built-ins + the user's *.json files (render::SetupLibrary).
    const render::SetupLibrary& getSetupLibrary() const noexcept { return setupLibrary; }   // V-001
    juce::String getSetupName() const                            { return renderer.getSetupName(); }   // V-001
    /** Shows the named setup (case-insensitive); `remember` saves it as the choice. V-001 */
    bool selectSetup (const juce::String& name, bool remember);
    void cycleSetup (int steps);   // V-001: +1 next, -1 previous, inside the current group (V-020); saved
    void cycleSetupGroup();        // V-020: the next group's setup last shown in this run, or its first; saved
    void reloadSetups();           // V-001: re-reads the setups folder, re-applies the current one

    // V-006: the setup editor.
    void openSetupEditor();
    void closeSetupEditor();
    SetupEditorComponent* getSetupEditor() noexcept;   // nullptr while closed
    /** Shows an edited setup live; saves nothing. */
    void previewSetup (const render::Setup& setup)  { renderer.setSetup (setup); }
    /** Writes a user setup (render::SetupLibrary::saveUserSetup), then shows it and saves the choice. */
    juce::Result saveUserSetup (const render::Setup& setup);
    juce::Result renameUserSetup (const juce::String& oldName, const juce::String& newName);
    /** Deletes a user setup; the setup before it in the list is shown instead. */
    juce::Result deleteUserSetup (const juce::String& name);

    /** How sustain-pedal-held notes are drawn; `remember` saves it as the choice. */
    void setPedalDisplay (render::RenderSettings::PedalDisplay, bool remember);
    render::RenderSettings::PedalDisplay getPedalDisplay() const { return renderer.getSettings().pedal; }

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
    juce::String getSetupToastText() const;   // V-020: "Featured: Night Prelude (1 of 5)"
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

    render::SetupLibrary setupLibrary;   // V-001
    double setupToastUntil = 0.0;        // V-001: show the setup name until then

    KeyRange keyRange;
    bool showFps = false;
    bool fullscreenRestorePending = false;     // restore saved fullscreen once on screen
    bool settingsPending = false;              // --settings: open once on screen

    std::unique_ptr<SettingsWindow> settingsWindow;
    std::unique_ptr<SetupEditorWindow> setupEditorWindow;   // V-006
    std::unique_ptr<EditorScript> editorScript;             // V-006: --editor-script
    bool setupEditorPending = false;                        // V-006: --edit-setup

    OverlayComponent fpsOverlay { OverlayComponent::Kind::text };
    OverlayComponent gearOverlay { OverlayComponent::Kind::gearButton };
    OverlayComponent setupOverlay { OverlayComponent::Kind::text };   // V-001
    juce::Component::SafePointer<juce::Component> keyWindow;   // where the KeyListener is attached
    juce::Point<float> lastMousePosition;
    double lastMouseMoveTime = 0.0;

    static constexpr int overlayTimerHz = 4;
    static constexpr double gearHideDelaySeconds = 2.5;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace glitter
