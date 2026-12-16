#include "Setup.h"

#include "JsonValues.h"

namespace glitter::render
{
namespace
{
// Sanity ranges for the look fields (the settings UI may use narrower ones).
constexpr float minNoteSpeed = 10.0f, maxNoteSpeed = 3000.0f;
constexpr float maxAmount = 2.0f;

juce::var layerToVar (const SetupLayer& layer)
{
    auto* obj = new juce::DynamicObject();
    juce::var result (obj);
    obj->setProperty ("type", layer.type);

    if (! layer.enabled)
        obj->setProperty ("enabled", false);

    if (layer.overlay)
        obj->setProperty ("overlay", true);

    if (! layer.params.isEmpty())
    {
        auto* params = new juce::DynamicObject();
        obj->setProperty ("params", juce::var (params));

        for (const auto& p : layer.params)
            params->setProperty (p.name, p.value.isDouble() ? json::fromFloat ((float) (double) p.value) : p.value);
    }

    return result;
}

bool layerFromVar (const juce::var& v, SetupLayer& out)
{
    // A bare string is a layer type with default parameters: "layers": [ "background", ... ]
    if (v.isString())
    {
        out = {};
        out.type = v.toString().trim();
        return out.type.isNotEmpty();
    }

    auto* obj = v.getDynamicObject();

    if (obj == nullptr)
        return false;

    const auto& props = obj->getProperties();
    out = {};
    out.type = props["type"].toString().trim();
    out.enabled = json::toBool (props["enabled"], true);
    out.overlay = json::toBool (props["overlay"], false);

    if (auto* params = props["params"].getDynamicObject())
        out.params = params->getProperties();

    return out.type.isNotEmpty();
}
} // namespace

std::vector<SetupLayer> Setup::getDefaultLayers()
{
    std::vector<SetupLayer> layers (3);
    layers[0].type = "background";
    layers[1].type = "trails";
    layers[2].type = "particles";
    return layers;
}

void Setup::applyTo (RenderSettings& settings) const
{
    settings.noteSpeed = noteSpeed;
    settings.particleAmount = particleAmount;
    settings.bloom = bloom;
    settings.bloomAmount = bloomAmount;
    settings.bloomRadius = bloomRadius;
    settings.bloomCompression = bloomCompression;
    settings.bloomReact = bloomReact;
    settings.theme = theme;
}

//==============================================================================
juce::var Setup::toVar() const
{
    auto* obj = new juce::DynamicObject();
    juce::var result (obj);

    obj->setProperty ("glitterSetup", formatVersion);
    obj->setProperty ("name", name);

    if (description.isNotEmpty())
        obj->setProperty ("description", description);

    obj->setProperty ("noteSpeed", json::fromFloat (noteSpeed));
    obj->setProperty ("particleAmount", json::fromFloat (particleAmount));
    obj->setProperty ("bloom", bloom);
    obj->setProperty ("bloomAmount", json::fromFloat (bloomAmount));
    obj->setProperty ("bloomRadius", json::fromFloat (bloomRadius));
    obj->setProperty ("bloomCompression", json::fromFloat (bloomCompression));
    obj->setProperty ("bloomReact", json::fromFloat (bloomReact));
    obj->setProperty ("theme", theme.toVar());

    juce::Array<juce::var> layerArray;
    for (const auto& layer : layers)
        layerArray.add (layerToVar (layer));

    obj->setProperty ("layers", layerArray);
    return result;
}

juce::String Setup::toJson() const
{
    return juce::JSON::toString (toVar(), juce::JSON::FormatOptions{}.withSpacing (juce::JSON::Spacing::multiLine));
}

juce::Result Setup::fromVar (const juce::var& v, Setup& out)
{
    auto* obj = v.getDynamicObject();

    if (obj == nullptr)
        return juce::Result::fail ("not a JSON object");

    const auto& props = obj->getProperties();
    Setup s;   // defaults for anything missing

    s.name = props["name"].toString().trim();
    s.description = props["description"].toString();
    s.noteSpeed = json::toFloat (props["noteSpeed"], s.noteSpeed, minNoteSpeed, maxNoteSpeed);
    s.particleAmount = json::toFloat (props["particleAmount"], s.particleAmount, 0.0f, maxAmount);
    s.bloom = json::toBool (props["bloom"], s.bloom);
    s.bloomAmount = json::toFloat (props["bloomAmount"], s.bloomAmount, 0.0f, maxAmount);
    s.bloomRadius = json::toFloat (props["bloomRadius"], s.bloomRadius, 0.0f, RenderSettings::maxBloomRadius);
    s.bloomCompression = json::toFloat (props["bloomCompression"], s.bloomCompression, 0.0f, 1.0f);
    s.bloomReact = json::toFloat (props["bloomReact"], s.bloomReact, 0.0f, 1.0f);

    if (props.contains ("theme"))
        s.theme = Theme::fromVar (props["theme"]);

    if (const auto* layerArray = props["layers"].getArray())
    {
        s.layers.clear();

        for (const auto& item : *layerArray)
        {
            SetupLayer layer;

            if (layerFromVar (item, layer))
                s.layers.push_back (std::move (layer));
        }
    }

    out = std::move (s);
    return juce::Result::ok();
}

juce::Result Setup::fromJson (const juce::String& text, Setup& out)
{
    juce::var parsed;
    const auto parse = juce::JSON::parse (text, parsed);

    if (parse.failed())
        return juce::Result::fail ("invalid JSON: " + parse.getErrorMessage());

    return fromVar (parsed, out);
}

juce::Result Setup::loadFrom (const juce::File& file, Setup& out)
{
    if (! file.existsAsFile())
        return juce::Result::fail ("file not found");

    constexpr juce::int64 maxFileSize = 4 * 1024 * 1024;

    if (file.getSize() > maxFileSize)
        return juce::Result::fail ("file too large");

    Setup s;
    const auto result = fromJson (file.loadFileAsString(), s);

    if (result.failed())
        return result;

    if (s.name.isEmpty())
        s.name = file.getFileNameWithoutExtension();

    out = std::move (s);
    return juce::Result::ok();
}

juce::Result Setup::saveTo (const juce::File& file) const
{
    const auto folder = file.getParentDirectory().createDirectory();

    if (folder.failed())
        return folder;

    return file.replaceWithText (toJson()) ? juce::Result::ok()
                                           : juce::Result::fail ("could not write " + file.getFullPathName());
}
} // namespace glitter::render
