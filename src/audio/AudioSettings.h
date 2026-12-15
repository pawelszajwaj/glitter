#pragma once

#include <juce_core/juce_core.h>

namespace glitter::audio
{
/** Everything the audio engine remembers between runs. Plain, copyable data: the settings
    window (C-002) can read and edit the first block of fields directly.

    Stored as XML in <user app data>/Glitter/audio.xml (%APPDATA%\Glitter\audio.xml on
    Windows). The device state is AudioDeviceManager's own <DEVICESETUP> XML; the plugin
    state is whatever the plugin returned from getStateInformation().
*/
struct AudioSettings
{
    // --- user-facing ---
    bool listenOnly = false;                    // no audio device, no plugin
    juce::String pluginName { "Addictive Keys" };
    int bufferSize = 128;                       // preferred device buffer size, samples

    // Stream copy (A-005): a copy of the plugin output on a normal Windows output, so
    // Discord / OBS can capture it (ASIO bypasses the Windows audio engine).
    bool streamCopy = false;
    juce::String streamCopyDevice;              // empty = the system default output
    float streamCopyGain = 1.0f;                // linear, 0..1

    // --- engine-managed ---
    juce::String deviceStateXml;                // AudioDeviceManager::createStateXml(), may be empty
    juce::String pluginStateName;               // which plugin pluginState belongs to
    juce::MemoryBlock pluginState;              // getStateInformation() of that plugin

    /** <user app data>/Glitter */
    static juce::File getSettingsFolder();

    /** <user app data>/Glitter/audio.xml */
    static juce::File getDefaultFile();

    /** Missing or unreadable file -> defaults. */
    static AudioSettings load (const juce::File& file);

    /** Writes atomically (temp file + move). Returns false on failure. */
    bool save (const juce::File& file) const;

    std::unique_ptr<juce::XmlElement> toXml() const;
    static AudioSettings fromXml (const juce::XmlElement& xml);
};
} // namespace glitter::audio
