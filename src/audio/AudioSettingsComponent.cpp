#include "AudioSettingsComponent.h"

#include "audio/AudioEngine.h"

namespace glitter::audio
{
AudioSettingsComponent::AudioSettingsComponent (AudioEngine& engineIn)
    : engine (engineIn)
{
    addAndMakeVisible (listenOnlyButton);
    addAndMakeVisible (pluginLabel);
    addAndMakeVisible (pluginBox);
    addAndMakeVisible (rescanButton);
    addAndMakeVisible (editorButton);
    addAndMakeVisible (statusLabel);

    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setMinimumHorizontalScale (1.0f);

    listenOnlyButton.onClick = [this]
    {
        engine.setListenOnly (listenOnlyButton.getToggleState());
    };

    pluginBox.setTextWhenNothingSelected ("(none)");
    pluginBox.onChange = [this]
    {
        const auto name = pluginBox.getText();

        if (name.isNotEmpty() && name != engine.getLoadedPluginName())
        {
            const auto error = engine.loadPlugin (name);

            if (error.isNotEmpty())
                statusLabel.setText (error, juce::dontSendNotification);
        }
    };

    rescanButton.onClick = [this] { engine.rescanPlugins(); };
    editorButton.onClick = [this] { engine.showPluginEditor(); };

    // Stream copy (A-005)
    for (auto* c : std::initializer_list<juce::Component*> { &streamHeading, &streamCopyButton, &streamDeviceLabel, &streamDeviceBox,
                                                             &streamGainLabel, &streamGainSlider, &streamStatusLabel })
        addAndMakeVisible (c);

    streamHeading.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    streamStatusLabel.setJustificationType (juce::Justification::topLeft);
    streamStatusLabel.setMinimumHorizontalScale (1.0f);
    streamCopyButton.onClick = [this] { applyStreamCopyChoice(); };
    streamDeviceBox.onChange = [this] { applyStreamCopyChoice(); };
    streamGainSlider.setRange (0.0, 100.0, 1.0);
    streamGainSlider.setTextValueSuffix (" %");
    streamGainSlider.setValue (engine.getSettings().streamCopyGain * 100.0, juce::dontSendNotification);
    streamGainSlider.onValueChange = [this] { engine.setStreamCopyGain (static_cast<float> (streamGainSlider.getValue() / 100.0)); };

    setSize (540, 640);

    engine.addChangeListener (this);
    refresh();
    startTimer (500); // stream-copy status line
}

AudioSettingsComponent::~AudioSettingsComponent()
{
    stopTimer();
    engine.removeChangeListener (this);
}

void AudioSettingsComponent::timerCallback()
{
    streamStatusLabel.setText ("Status: " + engine.getStreamCopyStatus(), juce::dontSendNotification);
}

void AudioSettingsComponent::applyStreamCopyChoice()
{
    const auto index = streamDeviceBox.getSelectedId() - 2; // id 1 = system default
    const auto device = index >= 0 ? streamDeviceNames[index] : juce::String();
    engine.setStreamCopy (streamCopyButton.getToggleState(), device);
}

void AudioSettingsComponent::refreshStreamCopy()
{
    streamCopyButton.setToggleState (engine.isStreamCopyOn(), juce::dontSendNotification);

    streamDeviceNames = engine.getStreamCopyDeviceNames();
    const auto choice = engine.getStreamCopyDeviceChoice();

    if (choice.isNotEmpty() && ! streamDeviceNames.contains (choice, true))
    {
        bool partial = false;

        for (const auto& n : streamDeviceNames)
            partial = partial || n.containsIgnoreCase (choice);

        if (! partial)
            streamDeviceNames.add (choice); // saved choice not present right now: keep showing it
    }

    streamDeviceBox.clear (juce::dontSendNotification);
    streamDeviceBox.addItem ("System default output", 1);

    for (int i = 0; i < streamDeviceNames.size(); ++i)
        streamDeviceBox.addItem (streamDeviceNames[i], i + 2);

    int selected = 1;

    if (choice.isNotEmpty())
    {
        for (int i = streamDeviceNames.size(); --i >= 0;)
            if (streamDeviceNames[i].containsIgnoreCase (choice))
                selected = i + 2;

        for (int i = 0; i < streamDeviceNames.size(); ++i)
            if (streamDeviceNames[i].equalsIgnoreCase (choice))
                selected = i + 2;
    }

    streamDeviceBox.setSelectedId (selected, juce::dontSendNotification);

    const bool hostMode = ! engine.isListenOnly();
    streamCopyButton.setEnabled (hostMode);
    streamDeviceBox.setEnabled (hostMode);
    streamGainSlider.setEnabled (hostMode);
    timerCallback();
}

void AudioSettingsComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void AudioSettingsComponent::updateDeviceSelector()
{
    // The device selector touches the device manager; in listen-only mode it stays away so
    // no device gets opened behind the user's back.
    const bool wantSelector = engine.isDeviceOpen();

    if (wantSelector && deviceSelector == nullptr)
    {
        deviceSelector = std::make_unique<juce::AudioDeviceSelectorComponent> (
            engine.getDeviceManager(),
            0, 0,     // no inputs
            2, 2,     // stereo out
            false, false, true, false);
        addAndMakeVisible (*deviceSelector);
        resized();
    }
    else if (! wantSelector && deviceSelector != nullptr)
    {
        deviceSelector = nullptr;
        resized();
    }
}

void AudioSettingsComponent::refresh()
{
    listenOnlyButton.setToggleState (engine.isListenOnly(), juce::dontSendNotification);

    auto names = engine.getAvailablePluginNames();
    const auto current = engine.getLoadedPluginName().isNotEmpty() ? engine.getLoadedPluginName()
                                                                   : engine.getSettings().pluginName;
    names.addIfNotAlreadyThere (current);

    pluginBox.clear (juce::dontSendNotification);
    pluginBox.addItemList (names, 1);
    pluginBox.setSelectedItemIndex (names.indexOf (current), juce::dontSendNotification);

    const bool hostMode = ! engine.isListenOnly();
    pluginBox.setEnabled (hostMode);
    rescanButton.setEnabled (hostMode);
    editorButton.setEnabled (engine.getLoadedPluginName().isNotEmpty());

    statusLabel.setText (engine.getDeviceDescription()
                             + (engine.getLoadedPluginName().isNotEmpty() ? "\nPlugin: " + engine.getLoadedPluginName()
                                                                          : juce::String()),
                         juce::dontSendNotification);

    refreshStreamCopy();
    updateDeviceSelector();
}

void AudioSettingsComponent::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
}

void AudioSettingsComponent::resized()
{
    auto area = getLocalBounds().reduced (12);

    listenOnlyButton.setBounds (area.removeFromTop (26));
    area.removeFromTop (8);

    auto row = area.removeFromTop (26);
    pluginLabel.setBounds (row.removeFromLeft (80));
    editorButton.setBounds (row.removeFromRight (140));
    row.removeFromRight (6);
    rescanButton.setBounds (row.removeFromRight (70));
    row.removeFromRight (6);
    pluginBox.setBounds (row);

    area.removeFromTop (6);
    statusLabel.setBounds (area.removeFromTop (60));
    area.removeFromTop (6);

    streamHeading.setBounds (area.removeFromTop (22));
    streamCopyButton.setBounds (area.removeFromTop (26));
    area.removeFromTop (4);

    row = area.removeFromTop (26);
    streamDeviceLabel.setBounds (row.removeFromLeft (80));
    streamDeviceBox.setBounds (row);
    area.removeFromTop (4);

    row = area.removeFromTop (26);
    streamGainLabel.setBounds (row.removeFromLeft (80));
    streamGainSlider.setBounds (row);
    area.removeFromTop (4);

    streamStatusLabel.setBounds (area.removeFromTop (40));
    area.removeFromTop (8);

    if (deviceSelector != nullptr)
        deviceSelector->setBounds (area);
}
} // namespace glitter::audio
