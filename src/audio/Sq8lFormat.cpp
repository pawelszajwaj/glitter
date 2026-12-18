#include "audio/Sq8lFormat.h"

#include "audio/Sq8lPlugin.h"

namespace glitter::audio
{
bool Sq8lFormat::isSq8lFile (const juce::File& file)
{
    if (! file.getFileName().equalsIgnoreCase (fileName) || ! file.existsAsFile())
        return false;

    // DOS header -> PE signature -> machine type 0x014C (32-bit x86).
    juce::FileInputStream in (file);

    if (! in.openedOk() || in.readShort() != 0x5A4D || ! in.setPosition (0x3C))
        return false;

    const auto peOffset = in.readInt();
    return peOffset > 0 && in.setPosition (peOffset) && in.readInt() == 0x00004550 && in.readShort() == 0x014C;
}

juce::PluginDescription Sq8lFormat::describe (const juce::File& file)
{
    juce::PluginDescription d;
    d.name = pluginName;
    d.descriptiveName = pluginName;
    d.pluginFormatName = formatName;
    d.category = "Instrument|Synth";
    d.manufacturerName = "Siegfried Kullmann";
    d.version = "0.91b";
    d.fileOrIdentifier = file.getFullPathName();
    d.lastFileModTime = file.getLastModificationTime();
    d.lastInfoUpdateTime = juce::Time::getCurrentTime();
    d.uniqueId = static_cast<int> (bridge::sq8lPluginId);
    d.deprecatedUid = d.uniqueId;
    d.isInstrument = true;
    d.numOutputChannels = 2;
    return d;
}

void Sq8lFormat::findAllTypesForFile (juce::OwnedArray<juce::PluginDescription>& results, const juce::String& f)
{
    if (isSq8lFile (juce::File (f)))
        results.add (new juce::PluginDescription (describe (juce::File (f))));
}

bool Sq8lFormat::pluginNeedsRescanning (const juce::PluginDescription& d)
{
    return juce::File (d.fileOrIdentifier).getLastModificationTime() != d.lastFileModTime;
}

juce::StringArray Sq8lFormat::searchPathsForPlugins (const juce::FileSearchPath& path, bool recursive, bool)
{
    juce::StringArray files;

    for (int i = 0; i < path.getNumPaths(); ++i)
        for (const auto& entry : juce::RangedDirectoryIterator (path[i], recursive, fileName, juce::File::findFiles))
            if (isSq8lFile (entry.getFile()))
                files.addIfNotAlreadyThere (entry.getFile().getFullPathName(), true);

    return files;
}

void Sq8lFormat::createPluginInstance (const juce::PluginDescription& description, double, int, PluginCreationCallback callback)
{
    auto helper = std::make_unique<BridgeProcess>();
    const auto error = helper->start (juce::File (description.fileOrIdentifier));

    if (error.isNotEmpty())
        callback (nullptr, error);
    else
        callback (std::make_unique<Sq8lPlugin> (std::move (helper), description), {});
}
} // namespace glitter::audio
