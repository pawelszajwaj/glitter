#include "AudioSettings.h"

namespace glitter::audio
{
namespace
{
constexpr auto rootTag = "GLITTERAUDIO";
constexpr auto deviceTag = "DEVICE";
constexpr auto pluginStateTag = "PLUGINSTATE";
constexpr auto streamCopyTag = "STREAMCOPY";
} // namespace

juce::File AudioSettings::getSettingsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Glitter");
}

juce::File AudioSettings::getDefaultFile()
{
    return getSettingsFolder().getChildFile ("audio.xml");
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
