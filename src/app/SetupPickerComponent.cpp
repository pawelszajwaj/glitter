#include "SetupPickerComponent.h"

#include "app/MainComponent.h"

namespace glitter
{
SetupPickerComponent::SetupPickerComponent (MainComponent& o)
    : owner (o)
{
    addAndMakeVisible (setupLabel);

    setupBox.setTitle ("Visual setup");
    setupBox.onChange = [this]
    {
        const auto i = setupBox.getSelectedItemIndex();

        if (juce::isPositiveAndBelow (i, listedNames.size()) && listedNames[i] != owner.getSetupName())
            owner.selectSetup (listedNames[i], true);
    };
    addAndMakeVisible (setupBox);

    folderButton.onClick = []
    {
        const auto folder = render::SetupLibrary::getUserFolder();
        folder.createDirectory();
        folder.startAsProcess();
    };
    addAndMakeVisible (folderButton);

    note.setText ("Your own setups: *.json files in that folder (F5 reloads them). F6 cycles.",
                  juce::dontSendNotification);
    note.setFont (juce::FontOptions (13.0f));
    note.setColour (juce::Label::textColourId, juce::Colours::grey);
    addAndMakeVisible (note);

    setSize (400, 62);
    refresh();
    startTimerHz (4);
}

void SetupPickerComponent::resized()
{
    auto r = getLocalBounds();
    auto row = r.removeFromTop (28);
    setupLabel.setBounds (row.removeFromLeft (110));
    folderButton.setBounds (row.removeFromRight (150));
    row.removeFromRight (8);
    setupBox.setBounds (row);
    r.removeFromTop (6);
    note.setBounds (r);
}

void SetupPickerComponent::timerCallback()
{
    refresh();
}

void SetupPickerComponent::refresh()
{
    const auto names = owner.getSetupLibrary().getNames();

    if (names != listedNames)
    {
        listedNames = names;
        setupBox.clear (juce::dontSendNotification);
        setupBox.addItemList (names, 1);
    }

    const auto current = listedNames.indexOf (owner.getSetupName());

    if (current != setupBox.getSelectedItemIndex())
        setupBox.setSelectedItemIndex (current, juce::dontSendNotification);
}
} // namespace glitter
