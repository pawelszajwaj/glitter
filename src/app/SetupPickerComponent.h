#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "app/SetupComboBox.h"

namespace glitter
{
class MainComponent;

/** V-001: the Visuals section of the settings window: a list of every setup by group, "Edit setup..."
    (opens the setup editor, V-006), a button that opens the folder for the user's own
    *.json setups, and the sustain pedal display. Follows changes made with F6 while open.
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
    SetupComboBox setupBox;
    juce::TextButton folderButton { "Open setups folder" };
    juce::TextButton editButton { "Edit setup..." };   // V-006
    juce::Label note;
    juce::Label pedalLabel { {}, "Sustain pedal" };
    juce::ComboBox pedalBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SetupPickerComponent)
};
} // namespace glitter
