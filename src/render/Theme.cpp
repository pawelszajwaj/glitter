#include "Theme.h"

#include "JsonValues.h"

namespace glitter::render
{
namespace
{
// Neutral keyboard shared by the darker themes.
void setStandardKeys (Theme& t)
{
    t.whiteKeyTop    = { 0.78f, 0.79f, 0.82f, 1.0f };
    t.whiteKeyBottom = { 0.94f, 0.95f, 0.97f, 1.0f };
    t.blackKeyTop    = { 0.07f, 0.07f, 0.09f, 1.0f };
    t.blackKeyBottom = { 0.19f, 0.19f, 0.22f, 1.0f };
    t.keyBed         = { 0.02f, 0.02f, 0.03f, 1.0f };
    t.rail           = { 0.10f, 0.10f, 0.13f, 1.0f };
}
} // namespace

Rgba Theme::getNoteColour (int note, int lowestNote, int highestNote) const noexcept
{
    switch (colouring)
    {
        case NoteColouring::single:
            return palette[0];

        case NoteColouring::hands:
            return note < splitNote ? leftHand : rightHand;

        case NoteColouring::gradient:
        default:
            break;
    }

    const auto span = juce::jmax (1, highestNote - lowestNote);
    const auto pos = juce::jlimit (0.0f, 1.0f, (float) (note - lowestNote) / (float) span) * 3.0f;
    const auto segment = juce::jmin (2, (int) pos);
    return palette[static_cast<size_t> (segment)].interpolatedWith (palette[static_cast<size_t> (segment + 1)],
                                                                    pos - (float) segment);
}

Theme Theme::midnight()
{
    Theme t;
    t.name = "Midnight";
    t.backgroundTop    = { 0.020f, 0.024f, 0.040f, 1.0f };
    t.backgroundBottom = { 0.050f, 0.060f, 0.090f, 1.0f };
    setStandardKeys (t);
    t.colouring = NoteColouring::gradient;
    t.palette = { { { 0.20f, 0.55f, 1.00f, 1.0f },     // low: deep blue
                    { 0.22f, 0.76f, 1.00f, 1.0f },     // ice blue
                    { 0.30f, 0.90f, 0.98f, 1.0f },     // cyan
                    { 0.55f, 0.95f, 0.95f, 1.0f } } }; // high: pale aqua
    t.leftHand  = t.palette[0];
    t.rightHand = t.palette[2];
    t.sustained = { 0.64f, 0.40f, 1.00f, 1.0f };
    t.hot       = { 0.88f, 0.97f, 1.00f, 1.0f };
    t.bloomThreshold = 0.45f;
    t.bloomIntensity = 0.9f;
    return t;
}

Theme Theme::aurora()
{
    Theme t;
    t.name = "Aurora";
    t.backgroundTop    = { 0.010f, 0.030f, 0.030f, 1.0f };
    t.backgroundBottom = { 0.030f, 0.060f, 0.055f, 1.0f };
    setStandardKeys (t);
    t.colouring = NoteColouring::gradient;
    t.palette = { { { 0.25f, 1.00f, 0.55f, 1.0f },     // low: green
                    { 0.15f, 0.85f, 0.90f, 1.0f },     // teal
                    { 0.55f, 0.45f, 1.00f, 1.0f },     // violet
                    { 1.00f, 0.40f, 0.80f, 1.0f } } }; // high: pink
    t.leftHand  = t.palette[0];
    t.rightHand = t.palette[2];
    t.sustained = { 0.30f, 0.45f, 0.75f, 1.0f };
    t.hot       = { 0.92f, 1.00f, 0.95f, 1.0f };
    t.bloomThreshold = 0.42f;
    t.bloomIntensity = 1.0f;
    return t;
}

Theme Theme::dusk()
{
    Theme t;
    t.name = "Dusk";
    t.backgroundTop    = { 0.030f, 0.015f, 0.035f, 1.0f };
    t.backgroundBottom = { 0.085f, 0.040f, 0.060f, 1.0f };
    setStandardKeys (t);
    t.keyBed = { 0.03f, 0.015f, 0.02f, 1.0f };
    t.rail   = { 0.16f, 0.08f, 0.10f, 1.0f };
    t.colouring = NoteColouring::hands;
    t.splitNote = 60;
    t.leftHand  = { 1.00f, 0.58f, 0.18f, 1.0f };   // amber
    t.rightHand = { 1.00f, 0.32f, 0.52f, 1.0f };   // rose
    t.palette = { { t.leftHand, t.leftHand, t.rightHand, t.rightHand } };
    t.sustained = { 0.62f, 0.28f, 0.80f, 1.0f };
    t.hot       = { 1.00f, 0.93f, 0.82f, 1.0f };
    t.bloomThreshold = 0.45f;
    t.bloomIntensity = 0.95f;
    return t;
}

Theme Theme::mono()
{
    Theme t;
    t.name = "Mono";
    t.backgroundTop    = { 0.0f, 0.0f, 0.0f, 1.0f };
    t.backgroundBottom = { 0.025f, 0.025f, 0.028f, 1.0f };
    setStandardKeys (t);
    // Greyer white keys, so keys lit in near-white still stand out.
    t.whiteKeyTop    = { 0.50f, 0.51f, 0.53f, 1.0f };
    t.whiteKeyBottom = { 0.64f, 0.65f, 0.67f, 1.0f };
    t.colouring = NoteColouring::single;
    t.palette = { { { 0.92f, 0.94f, 0.97f, 1.0f },
                    { 0.92f, 0.94f, 0.97f, 1.0f },
                    { 0.92f, 0.94f, 0.97f, 1.0f },
                    { 0.92f, 0.94f, 0.97f, 1.0f } } };
    t.leftHand  = t.palette[0];
    t.rightHand = t.palette[0];
    t.sustained = { 0.45f, 0.50f, 0.58f, 1.0f };
    t.hot       = { 1.0f, 1.0f, 1.0f, 1.0f };
    t.bloomThreshold = 0.55f;
    t.bloomIntensity = 0.6f;
    return t;
}

std::array<Theme, Theme::numBuiltInThemes> Theme::getBuiltInThemes()
{
    return { midnight(), aurora(), dusk(), mono() };
}

Theme Theme::getBuiltInTheme (const juce::String& name)
{
    for (auto& t : getBuiltInThemes())
        if (t.name.equalsIgnoreCase (name))
            return t;

    return midnight();
}

//==============================================================================
namespace
{
// Every colour field, by JSON key.
template <typename ThemeType, typename Fn>   // Theme or const Theme
void forEachColour (ThemeType& t, Fn&& fn)
{
    fn ("backgroundTop", t.backgroundTop);
    fn ("backgroundBottom", t.backgroundBottom);
    fn ("whiteKeyTop", t.whiteKeyTop);
    fn ("whiteKeyBottom", t.whiteKeyBottom);
    fn ("blackKeyTop", t.blackKeyTop);
    fn ("blackKeyBottom", t.blackKeyBottom);
    fn ("keyBed", t.keyBed);
    fn ("rail", t.rail);
    fn ("leftHand", t.leftHand);
    fn ("rightHand", t.rightHand);
    fn ("sustained", t.sustained);
    fn ("hot", t.hot);
}

const char* colouringName (Theme::NoteColouring c)
{
    switch (c)
    {
        case Theme::NoteColouring::single: return "single";
        case Theme::NoteColouring::hands:  return "hands";
        case Theme::NoteColouring::gradient:
        default:                           return "gradient";
    }
}
} // namespace

juce::var Theme::toVar() const
{
    auto* obj = new juce::DynamicObject();
    juce::var result (obj);

    obj->setProperty ("name", name);
    forEachColour (*this, [obj] (const char* key, const Rgba& c) { obj->setProperty (key, json::fromColour (c)); });
    obj->setProperty ("colouring", colouringName (colouring));

    juce::Array<juce::var> pal;
    for (const auto& c : palette)
        pal.add (json::fromColour (c));

    obj->setProperty ("palette", pal);
    obj->setProperty ("splitNote", splitNote);
    obj->setProperty ("bloomThreshold", json::fromFloat (bloomThreshold));
    obj->setProperty ("bloomIntensity", json::fromFloat (bloomIntensity));
    return result;
}

Theme Theme::fromVar (const juce::var& v)
{
    if (v.isString())
        return getBuiltInTheme (v.toString().trim());

    auto* obj = v.getDynamicObject();

    if (obj == nullptr)
        return midnight();

    const auto& props = obj->getProperties();
    auto t = getBuiltInTheme (props["base"].toString());

    if (props["name"].isString() && props["name"].toString().trim().isNotEmpty())
        t.name = props["name"].toString().trim();

    forEachColour (t, [&props] (const char* key, Rgba& c) { json::toColour (props[key], c); });

    const auto colouring = props["colouring"].toString();
    for (auto c : { NoteColouring::single, NoteColouring::gradient, NoteColouring::hands })
        if (colouring.equalsIgnoreCase (colouringName (c)))
            t.colouring = c;

    if (const auto* pal = props["palette"].getArray())
        for (int i = 0; i < juce::jmin (pal->size(), (int) t.palette.size()); ++i)
            json::toColour (pal->getReference (i), t.palette[static_cast<size_t> (i)]);

    t.splitNote = juce::roundToInt (json::toFloat (props["splitNote"], (float) t.splitNote, 0.0f, 127.0f));
    t.bloomThreshold = json::toFloat (props["bloomThreshold"], t.bloomThreshold, 0.0f, 1.0f);
    t.bloomIntensity = json::toFloat (props["bloomIntensity"], t.bloomIntensity, 0.0f, 4.0f);
    return t;
}
} // namespace glitter::render
