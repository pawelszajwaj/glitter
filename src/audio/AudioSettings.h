#pragma once

#include <juce_core/juce_core.h>

#include <map>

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

    // Plugin folders (A-006): every folder searched (recursively) for VST3 plugins. VST3
    // only: other files in them (VST2 .dll etc.) are ignored. Saved as given by the user.
    juce::StringArray pluginFolders = getDefaultPluginFolders();

    // --- engine-managed ---
    juce::String deviceStateXml;                // AudioDeviceManager::createStateXml(), may be empty
    juce::String pluginStateName;               // which plugin pluginState belongs to
    juce::MemoryBlock pluginState;              // getStateInformation() of that plugin
    std::map<juce::String, juce::MemoryBlock> otherPluginStates;  // of plugins used before it (A-007)

    /** Makes state the current one; the previous plugin's is kept in otherPluginStates, so
        switching back to it restores its sound. */
    void storePluginState (const juce::String& name, juce::MemoryBlock state);

    /** The saved state of a plugin (any case), or nullptr. */
    const juce::MemoryBlock* findPluginState (const juce::String& name) const;

    /** The standard VST3 folders of this platform (the same ones JUCE's VST3 format
        searches by default), whether or not they exist. */
    static juce::StringArray getStandardVst3Folders();

    /** Extra folders added to the defaults if they exist (Windows: D:\Music\VST,
        D:\Music\Ample Sound; none elsewhere). */
    static juce::StringArray getExtraDefaultPluginFolderCandidates();

    /** standard + those extras that are existing directories, without duplicates
        (case-insensitive, trailing separators ignored). */
    static juce::StringArray makeDefaultPluginFolders (const juce::StringArray& standard,
                                                       const juce::StringArray& extraCandidates);

    /** makeDefaultPluginFolders (getStandardVst3Folders(), getExtraDefaultPluginFolderCandidates()) */
    static juce::StringArray getDefaultPluginFolders();

    /** Adds a folder unless it's already in the list (same path, any case / trailing
        separator). Returns true if it was added. */
    static bool addFolderIfMissing (juce::StringArray& folders, const juce::String& folder);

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
