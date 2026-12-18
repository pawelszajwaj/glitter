#include "AudioSettings.h"

namespace glitter::audio
{
namespace
{
constexpr auto rootTag = "GLITTERAUDIO";
constexpr auto deviceTag = "DEVICE";
constexpr auto pluginStateTag = "PLUGINSTATE";
constexpr auto otherPluginStateTag = "OTHERPLUGINSTATE";
constexpr auto streamCopyTag = "STREAMCOPY";
constexpr auto pluginFoldersTag = "PLUGINFOLDERS";
constexpr auto folderTag = "FOLDER";

juce::String normalisedFolder (const juce::String& folder)
{
    auto path = folder.trim().unquoted().trim();

    while (path.length() > 1 && (path.endsWithChar ('\\') || path.endsWithChar ('/'))
           && ! path.endsWith (":\\") && ! path.endsWith (":/"))
        path = path.dropLastCharacters (1);

    return path;
}
} // namespace

juce::StringArray AudioSettings::getStandardVst3Folders()
{
   #if JUCE_WINDOWS
    const auto localAppData = juce::File::getSpecialLocation (juce::File::windowsLocalAppData).getFullPathName();
    const auto programFiles = juce::File::getSpecialLocation (juce::File::windowsProgramFilesCommon).getFullPathName();
    return { programFiles + "\\VST3", localAppData + "\\Programs\\Common\\VST3" };
   #elif JUCE_MAC
    return { "~/Library/Audio/Plug-Ins/VST3", "/Library/Audio/Plug-Ins/VST3" };
   #else
    return { "~/.vst3", "/usr/local/lib/vst3", "/usr/lib/vst3" };
   #endif
}

juce::StringArray AudioSettings::getExtraDefaultPluginFolderCandidates()
{
   #if JUCE_WINDOWS
    return { "D:\\Music\\VST", "D:\\Music\\Ample Sound" };
   #else
    return {};
   #endif
}

bool AudioSettings::addFolderIfMissing (juce::StringArray& folders, const juce::String& folder)
{
    const auto path = normalisedFolder (folder);

    if (path.isEmpty())
        return false;

    for (const auto& existing : folders)
        if (normalisedFolder (existing).equalsIgnoreCase (path))
            return false;

    folders.add (path);
    return true;
}

juce::StringArray AudioSettings::makeDefaultPluginFolders (const juce::StringArray& standard,
                                                           const juce::StringArray& extraCandidates)
{
    juce::StringArray folders;

    for (const auto& folder : standard)
        addFolderIfMissing (folders, folder);

    for (const auto& folder : extraCandidates)
        if (juce::File::isAbsolutePath (normalisedFolder (folder)) && juce::File (normalisedFolder (folder)).isDirectory())
            addFolderIfMissing (folders, folder);

    return folders;
}

juce::StringArray AudioSettings::getDefaultPluginFolders()
{
    return makeDefaultPluginFolders (getStandardVst3Folders(), getExtraDefaultPluginFolderCandidates());
}

juce::File AudioSettings::getSettingsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Glitter");
}

juce::File AudioSettings::getDefaultFile()
{
    return getSettingsFolder().getChildFile ("audio.xml");
}

void AudioSettings::storePluginState (const juce::String& name, juce::MemoryBlock state)
{
    if (pluginState.getSize() > 0 && pluginStateName.isNotEmpty() && ! pluginStateName.equalsIgnoreCase (name))
        otherPluginStates[pluginStateName] = std::move (pluginState);

    std::erase_if (otherPluginStates, [&name] (const auto& other) { return other.first.equalsIgnoreCase (name); });
    pluginStateName = name;
    pluginState = std::move (state);
}

const juce::MemoryBlock* AudioSettings::findPluginState (const juce::String& name) const
{
    if (pluginStateName.equalsIgnoreCase (name) && pluginState.getSize() > 0)
        return &pluginState;

    for (const auto& [otherName, state] : otherPluginStates)
        if (otherName.equalsIgnoreCase (name))
            return &state;

    return nullptr;
}

std::unique_ptr<juce::XmlElement> AudioSettings::toXml() const
{
    auto xml = std::make_unique<juce::XmlElement> (rootTag);
    xml->setAttribute ("version", 1);
    xml->setAttribute ("listenOnly", listenOnly);
    xml->setAttribute ("plugin", pluginName);
    xml->setAttribute ("bufferSize", bufferSize);

    auto* copy = xml->createNewChildElement (streamCopyTag);
    copy->setAttribute ("enabled", streamCopy);
    copy->setAttribute ("device", streamCopyDevice);
    copy->setAttribute ("gain", static_cast<double> (streamCopyGain));

    auto* folders = xml->createNewChildElement (pluginFoldersTag);

    for (const auto& folder : pluginFolders)
        folders->createNewChildElement (folderTag)->setAttribute ("path", folder);

    if (auto device = juce::parseXML (deviceStateXml))
    {
        auto* holder = xml->createNewChildElement (deviceTag);
        holder->addChildElement (device.release());
    }

    if (pluginState.getSize() > 0)
    {
        auto* state = xml->createNewChildElement (pluginStateTag);
        state->setAttribute ("plugin", pluginStateName);
        state->addTextElement (pluginState.toBase64Encoding());
    }

    for (const auto& [name, block] : otherPluginStates)
    {
        auto* state = xml->createNewChildElement (otherPluginStateTag);
        state->setAttribute ("plugin", name);
        state->addTextElement (block.toBase64Encoding());
    }

    return xml;
}

AudioSettings AudioSettings::fromXml (const juce::XmlElement& xml)
{
    AudioSettings settings;

    if (! xml.hasTagName (rootTag))
        return settings;

    settings.listenOnly = xml.getBoolAttribute ("listenOnly", settings.listenOnly);
    settings.pluginName = xml.getStringAttribute ("plugin", settings.pluginName);
    settings.bufferSize = xml.getIntAttribute ("bufferSize", settings.bufferSize);

    if (auto* copy = xml.getChildByName (streamCopyTag))
    {
        settings.streamCopy = copy->getBoolAttribute ("enabled", settings.streamCopy);
        settings.streamCopyDevice = copy->getStringAttribute ("device", settings.streamCopyDevice);
        settings.streamCopyGain = juce::jlimit (0.0f, 1.0f, static_cast<float> (copy->getDoubleAttribute ("gain", settings.streamCopyGain)));
    }

    // No <PLUGINFOLDERS> (older file) -> defaults; an empty one is the user's choice.
    if (auto* folders = xml.getChildByName (pluginFoldersTag))
    {
        settings.pluginFolders.clear();

        for (auto* folder : folders->getChildWithTagNameIterator (folderTag))
            addFolderIfMissing (settings.pluginFolders, folder->getStringAttribute ("path"));
    }

    if (auto* holder = xml.getChildByName (deviceTag))
        if (auto* device = holder->getFirstChildElement())
            settings.deviceStateXml = device->toString (juce::XmlElement::TextFormat().singleLine().withoutHeader());

    if (auto* state = xml.getChildByName (pluginStateTag))
    {
        juce::MemoryBlock block;

        if (block.fromBase64Encoding (state->getAllSubText().trim()))
        {
            settings.pluginStateName = state->getStringAttribute ("plugin");
            settings.pluginState = std::move (block);
        }
    }

    for (auto* state : xml.getChildWithTagNameIterator (otherPluginStateTag))
    {
        juce::MemoryBlock block;
        const auto name = state->getStringAttribute ("plugin");

        if (name.isNotEmpty() && block.fromBase64Encoding (state->getAllSubText().trim()))
            settings.otherPluginStates[name] = std::move (block);
    }

    return settings;
}

AudioSettings AudioSettings::load (const juce::File& file)
{
    if (auto xml = juce::parseXML (file))
        return fromXml (*xml);

    return {};
}

bool AudioSettings::save (const juce::File& file) const
{
    if (! file.getParentDirectory().createDirectory())
        return false;

    juce::TemporaryFile temp (file);

    if (! toXml()->writeTo (temp.getFile()))
        return false;

    return temp.overwriteTargetFileWithTemporary();
}
} // namespace glitter::audio
