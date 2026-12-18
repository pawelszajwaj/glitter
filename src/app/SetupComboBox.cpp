#include "SetupComboBox.h"

namespace glitter
{
bool SetupComboBox::refresh (const render::SetupLibrary& library)
{
    const auto names = library.getNames();

    if (names == listedNames)
        return false;

    listedNames = names;
    clear (juce::dontSendNotification);

    for (const auto group : render::SetupLibrary::allGroups)
    {
        const auto members = library.getGroupMembers (group);

        if (members.empty())
            continue;

        addSectionHeading (render::SetupLibrary::getGroupName (group));

        for (const auto i : members)
            addItem (listedNames[i], i + 1);
    }

    return true;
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
