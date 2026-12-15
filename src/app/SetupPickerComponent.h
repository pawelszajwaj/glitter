#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace glitter
{
class MainComponent;

/** V-001: the Visuals section of the settings window, for now just a setup picker (the
    full setup editor is V-006): a list of every setup, and a button that opens the
    folder for the user's own *.json setups. Follows changes made with F6 while open.
*/
class SetupPickerComponent final : public juce::Component,
                                   private juce::Timer
{
public:
    explicit SetupPickerComponent (MainComponent& owner);

    void resized() override;

private:
    void timerCallback() override;
    void refresh();

    MainComponent& owner;
    juce::Label setupLabel { {}, "Setup" };
    juce::ComboBox setupBox;
    juce::TextButton folderButton { "Open setups folder" };
    juce::Label note;
    juce::Label pedalLabel { {}, "Sustain pedal" };
    juce::ComboBox pedalBox;
    juce::StringArray listedNames;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SetupPickerComponent)
};
} // namespace glitter
