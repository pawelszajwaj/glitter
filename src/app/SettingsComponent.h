#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "midi/MidiDevicePicker.h"

#include <memory>

namespace glitter
{
class MainComponent;

/** The settings panel: MIDI input, audio, visuals, display.

    Edits go straight to MainComponent, which applies and persists them (AppSettings).
    Audio (Lane A) and Visuals (Lane B) sections are components their lanes provide;
    when one is missing a placeholder is shown.
*/
class SettingsComponent final : public juce::Component,
                                private juce::Timer
{
public:
    SettingsComponent (MainComponent& owner,
                       std::unique_ptr<juce::Component> audioSection,
                       std::unique_ptr<juce::Component> visualsSection);
    ~SettingsComponent() override;

    /** Height that fits everything at the current width. */
    int getIdealHeight();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Section
    {
        juce::Label heading;
        juce::Rectangle<int> area;
    };

    void timerCallback() override;
    void refreshMidi();
    void midiInputChosen();
    void refreshThru();
    void thruChanged();
    void refreshDisplay();
    int layout (int width, bool apply);

    MainComponent& owner;

    Section midiSection, audioSection, visualsSection, displaySection;

    // MIDI
    juce::Label midiInputLabel { {}, "Input device" };
    juce::ComboBox midiInputBox;
    juce::Label midiStatus;
    juce::Array<midi::MidiDeviceEntry> listedInputs;   // what midiInputBox shows, index = item id - firstDeviceId
    midi::MidiDeviceEntry missingChoice;               // chosen device that is not connected

    // MIDI thru (C-004)
    juce::ToggleButton thruToggle { "MIDI thru to" };
    juce::ComboBox thruOutputBox;
    juce::Label thruStatus;
    juce::Array<midi::MidiDeviceEntry> listedOutputs;
    midi::MidiDeviceEntry missingThru;

    // Audio / Visuals: provided by Lanes A / B, or a placeholder
    std::unique_ptr<juce::Component> audioContent, visualsContent;
    juce::Label audioPlaceholder, visualsPlaceholder;

    // Display
    juce::Label keyRangeLabel { {}, "Key range" };
    juce::ComboBox keyRangeBox;
    juce::ToggleButton fullscreenToggle { "Fullscreen (F11, Esc to leave)" };
    juce::ToggleButton fpsToggle { "Show FPS (F3)" };
    juce::Label keyRangeNote;

    juce::Label shortcuts, fileLocation;

    static constexpr int autoItemId = 1, missingItemId = 2, firstDeviceId = 10;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsComponent)
};
} // namespace glitter
