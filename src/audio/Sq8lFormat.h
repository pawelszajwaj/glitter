#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace glitter::audio
{
/** The plugin "format" that knows exactly one plugin: SQ8L.dll, an old 32-bit instrument that
    runs in GlitterBridge32.exe (A-007, Windows only). Not general VST2 support: other DLLs are
    never opened, listed or run (user decision).

    Scanning only looks for the file name and reads the file's header; no DLL is loaded and no
    helper is started. The plugin ID is checked by the helper when SQ8L is loaded to play.
*/
class Sq8lFormat final : public juce::AudioPluginFormat
{
public:
    static constexpr auto formatName = "SQ8L (32-bit helper)";
    static constexpr auto pluginName = "SQ8L";
    static constexpr auto fileName = "SQ8L.dll";

    /** True for a file called SQ8L.dll that is a 32-bit x86 DLL. */
    static bool isSq8lFile (const juce::File& file);

    /** The list entry for such a file. */
    static juce::PluginDescription describe (const juce::File& file);

    juce::String getName() const override                                           { return formatName; }
    bool fileMightContainThisPluginType (const juce::String& f) override            { return isSq8lFile (juce::File (f)); }
    juce::String getNameOfPluginFromIdentifier (const juce::String&) override       { return pluginName; }
    void findAllTypesForFile (juce::OwnedArray<juce::PluginDescription>&, const juce::String&) override;
    bool pluginNeedsRescanning (const juce::PluginDescription&) override;
    bool doesPluginStillExist (const juce::PluginDescription& d) override           { return isSq8lFile (juce::File (d.fileOrIdentifier)); }
    bool canScanForPlugins() const override                                         { return true; }
    bool isTrivialToScan() const override                                           { return true; }
    juce::StringArray searchPathsForPlugins (const juce::FileSearchPath&, bool recursive, bool) override;
    juce::FileSearchPath getDefaultLocationsToSearch() override                     { return {}; }
    bool requiresUnblockedMessageThreadDuringCreation (const juce::PluginDescription&) const override   { return false; }

private:
    void createPluginInstance (const juce::PluginDescription&, double sampleRate, int blockSize, PluginCreationCallback) override;
};
} // namespace glitter::audio
