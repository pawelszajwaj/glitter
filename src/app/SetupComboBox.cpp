#include "SetupComboBox.h"

#include "SetupMenu.h"

namespace glitter
{
bool SetupComboBox::refresh (const render::SetupLibrary& library)
{
    const auto names = library.getNames();

    if (names == listedNames)
        return false;

    listedNames = names;
    clear (juce::dontSendNotification);
    SetupMenu::addSetups (*getRootMenu(), library);   // V-023
    return true;
}

void SetupComboBox::showPopup()
{
    SetupMenu::tick (*getRootMenu(), getSelectedId());   // the box itself doesn't tick submenus
    juce::ComboBox::showPopup();
}

void SetupComboBox::showSetup (const juce::String& name)
{
    const auto id = listedNames.indexOf (name) + 1;   // 0 = nothing selected

    if (id != getSelectedId())
        setSelectedId (id, juce::dontSendNotification);
}

juce::String SetupComboBox::getChosenSetup() const
{
    return listedNames[getSelectedId() - 1];   // empty if out of range
}
} // namespace glitter
