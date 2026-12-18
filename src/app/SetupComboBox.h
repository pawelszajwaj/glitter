#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "render/SetupLibrary.h"

namespace glitter
{
/** V-020: a list of every setup under its group's heading (SetupMenu). Items are found by
    name, never by position, as the order shown differs from the library's. */
class SetupComboBox final : public juce::ComboBox
{
public:
    SetupComboBox() = default;

    /** Fills the list again if the library's setups changed; true if it did. */
    bool refresh (const render::SetupLibrary& library);

    /** Ticks the named setup (none if it isn't listed) without calling onChange. */
    void showSetup (const juce::String& name);

    /** The chosen setup's name; empty if none. */
    juce::String getChosenSetup() const;

    void showPopup() override;   // V-023

private:
    juce::StringArray listedNames;   // in library order; item id = index + 1

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SetupComboBox)
};
} // namespace glitter
