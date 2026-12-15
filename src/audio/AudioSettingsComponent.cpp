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

    engine.addChangeListener (this);
    refresh();
}

AudioSettingsComponent::~AudioSettingsComponent()
{
    engine.removeChangeListener (this);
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

    if (deviceSelector != nullptr)
        deviceSelector->setBounds (area);
}
} // namespace glitter::audio
