#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace glitter::audio
{
class AudioEngine;

/** Ready-made audio settings panel for the settings window (C-002): listen-only toggle,
    instrument plugin choice (+ rescan, open plugin window), and JUCE's device selector
    (device type, output device, sample rate, buffer size).

    Changes apply immediately and are saved by the engine. Message thread only; must not
    outlive the engine.
*/
class AudioSettingsComponent final : public juce::Component,
                                     private juce::ChangeListener
{
public:
    explicit AudioSettingsComponent (AudioEngine& engine);
    ~AudioSettingsComponent() override;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    AudioEngine& engine;

    juce::ToggleButton listenOnlyButton { "Listen-only (no audio device; use Addictive Keys standalone)" };
    juce::Label pluginLabel { {}, "Instrument" };
    juce::ComboBox pluginBox;
    juce::TextButton rescanButton { "Rescan" };
    juce::TextButton editorButton { "Open plugin window" };
    juce::Label statusLabel;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> deviceSelector;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refresh();
    void updateDeviceSelector();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSettingsComponent)
};
} // namespace glitter::audio
