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

    editButton.setTooltip ("Change colours, layers, keyboard, sparks and background; save your own (Ctrl+E)");
    editButton.onClick = [this] { owner.openSetupEditor(); };   // V-006
    addAndMakeVisible (editButton);

    note.setText ("Edit setup changes everything live and saves your own setups. F6 cycles setups, F5 reloads the folder.",
                  juce::dontSendNotification);
    note.setFont (juce::FontOptions (13.0f));
    note.setColour (juce::Label::textColourId, juce::Colours::grey);
    addAndMakeVisible (note);

    addAndMakeVisible (pedalLabel);
    pedalBox.setTitle ("Sustain pedal");
    pedalBox.addItem ("Off - notes end when the finger lifts", 1);
    pedalBox.addItem ("Held - pedal-held notes look like held keys", 2);
    pedalBox.addItem ("Lines - thin stem while the pedal holds a note", 3);
    pedalBox.onChange = [this]
    {
        using P = render::RenderSettings::PedalDisplay;
        const auto id = pedalBox.getSelectedId();

        if (id > 0)
            owner.setPedalDisplay (id == 1 ? P::off : id == 3 ? P::lines : P::held, true);
    };
    addAndMakeVisible (pedalBox);

    setSize (400, 134);
    refresh();
    startTimerHz (4);
}

void SetupPickerComponent::resized()
{
    auto r = getLocalBounds();
    auto row = r.removeFromTop (28);
    setupLabel.setBounds (row.removeFromLeft (110));
    setupBox.setBounds (row);
    r.removeFromTop (6);
    row = r.removeFromTop (28);   // V-006
    row.removeFromLeft (110);
    editButton.setBounds (row.removeFromLeft (130));
    row.removeFromLeft (8);
    folderButton.setBounds (row.removeFromLeft (150));
    r.removeFromTop (6);
    note.setBounds (r.removeFromTop (28));
    r.removeFromTop (6);
    row = r.removeFromTop (28);
    pedalLabel.setBounds (row.removeFromLeft (110));
    pedalBox.setBounds (row);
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

    using P = render::RenderSettings::PedalDisplay;
    const auto pedal = owner.getPedalDisplay();
    const int pedalId = pedal == P::off ? 1 : pedal == P::lines ? 3 : 2;

    if (pedalBox.getSelectedId() != pedalId)
        pedalBox.setSelectedId (pedalId, juce::dontSendNotification);

    const auto current = listedNames.indexOf (owner.getSetupName());

    if (current != setupBox.getSelectedItemIndex())
        setupBox.setSelectedItemIndex (current, juce::dontSendNotification);
}
} // namespace glitter
