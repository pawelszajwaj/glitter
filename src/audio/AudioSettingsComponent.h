#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace glitter::audio
{
class AudioEngine;

/** Ready-made audio settings panel for the settings window (C-002): listen-only toggle,
    instrument plugin choice (+ rescan, open plugin window), stream copy for Discord / OBS
    (on/off, output, volume, status) and JUCE's device selector (device type, output device,
    sample rate, buffer size).

    Changes apply immediately and are saved by the engine. Message thread only; must not
    outlive the engine.
*/
class AudioSettingsComponent final : public juce::Component,
                                     private juce::ChangeListener,
                                     private juce::Timer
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

    juce::Label streamHeading { {}, "Stream copy (Discord / OBS)" };
    juce::ToggleButton streamCopyButton { "Also play the sound on a Windows output, so screen share / OBS can capture it" };
    juce::Label streamDeviceLabel { {}, "Output" };
    juce::ComboBox streamDeviceBox;
    juce::Label streamGainLabel { {}, "Volume" };
    juce::Slider streamGainSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Label streamStatusLabel;
    juce::StringArray streamDeviceNames;

    std::unique_ptr<juce::AudioDeviceSelectorComponent> deviceSelector;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void refresh();
    void refreshStreamCopy();
    void applyStreamCopyChoice();
    void updateDeviceSelector();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSettingsComponent)
};
} // namespace glitter::audio
