#include "Theme.h"

#include "JsonValues.h"

#include <cmath>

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


// Blend through the 4 palette stops, t = 0 (palette[0]) to 1 (palette[3]).
Rgba paletteAt (const std::array<Rgba, 4>& palette, float t) noexcept
{
    const auto pos = juce::jlimit (0.0f, 1.0f, t) * 3.0f;
    const auto segment = juce::jmin (2, (int) pos);
    return palette[static_cast<size_t> (segment)].interpolatedWith (palette[static_cast<size_t> (segment + 1)],
                                                                    pos - (float) segment);
}

struct Hsv
{
    float h = 0.0f, s = 0.0f, v = 0.0f;   // hue in turns
};

Hsv toHsv (const Rgba& c) noexcept
{
    const auto mx = juce::jmax (c.r, c.g, c.b);
    const auto d = mx - juce::jmin (c.r, c.g, c.b);
    Hsv out;
    out.v = mx;
    out.s = mx > 0.0f ? d / mx : 0.0f;

    if (d <= 0.0f)
        return out;

    float h;
    if (mx == c.r)       h = (c.g - c.b) / d;
    else if (mx == c.g)  h = (c.b - c.r) / d + 2.0f;
    else                 h = (c.r - c.g) / d + 4.0f;

    h /= 6.0f;
    out.h = h - std::floor (h);
    return out;
}

float smoothStep (float t) noexcept
{
    t = juce::jlimit (0.0f, 1.0f, t);
    return t * t * (3.0f - 2.0f * t);
}

// From a to b (t 0–1) the shorter way round the hue wheel: saturation and brightness blend
// linearly, so two vivid colours stay vivid in between (an RGB blend goes greyish).
Rgba blendHsv (const Rgba& a, const Rgba& b, float t) noexcept
{
    if (t <= 0.0f)  return a;
    if (t >= 1.0f)  return b;

    auto ha = toHsv (a), hb = toHsv (b);
    constexpr float greyish = 0.02f;   // no meaningful hue: take the other colour's

    if (ha.s < greyish)  ha.h = hb.h;
    if (hb.s < greyish)  hb.h = ha.h;

    auto dh = hb.h - ha.h;
    dh -= std::round (dh);   // -0.5..0.5: the shorter way

    auto c = Theme::fromHsv (ha.h + dh * t, ha.s + (hb.s - ha.s) * t, ha.v + (hb.v - ha.v) * t);
    c.a = a.a + (b.a - a.a) * t;
    return c;
}
} // namespace

Rgba Theme::fromHsv (float hue, float saturation, float value) noexcept
{
    hue -= std::floor (hue);
    saturation = juce::jlimit (0.0f, 1.0f, saturation);
    value = juce::jlimit (0.0f, 1.0f, value);

    const auto h = hue * 6.0f;
    const auto sector = juce::jmin (5, (int) h);
    const auto f = h - (float) sector;
    const auto p = value * (1.0f - saturation);
    const auto q = value * (1.0f - saturation * f);
    const auto u = value * (1.0f - saturation * (1.0f - f));

    switch (sector)
    {
        case 0:  return { value, u, p, 1.0f };
        case 1:  return { q, value, p, 1.0f };
        case 2:  return { p, value, u, 1.0f };
        case 3:  return { p, q, value, 1.0f };
        case 4:  return { u, p, value, 1.0f };
        default: return { value, p, q, 1.0f };
    }
}

int Theme::getDriftLoopSteps() const noexcept
{
    if (! driftWheel)
        return juce::jlimit (minDriftStops, maxDriftStops, driftStops);

    return std::abs (hueSpan) >= 0.999f ? 1 : 2;
}

Rgba Theme::getDriftColourAtStep (double step) const noexcept
{
    const auto loop = getDriftLoopSteps();
    auto pos = std::fmod (step, (double) loop);

    if (pos < 0.0)
        pos += loop;

    const auto index = juce::jlimit (0, loop - 1, (int) pos);
    const auto t = (float) (pos - index);

    if (driftWheel)
    {
        // Full turn: a steady pace round the wheel. Smaller span: there (step 0–1) and back
        // (1–2), eased at both ends so it never stops dead.
        const auto along = loop == 1 ? t : smoothStep (index == 0 ? t : 1.0f - t);
        return fromHsv (hueStart + hueSpan * along, hueSaturation, hueBrightness);
    }

    const auto& from = palette[static_cast<size_t> (index)];
    const auto& to = palette[static_cast<size_t> ((index + 1) % loop)];
    return blendHsv (from, to, smoothStep (t));
}

Rgba Theme::getDriftColour (double seconds) const noexcept
{
    return getDriftColourAtStep (seconds / (double) juce::jlimit (minDriftSeconds, maxDriftSeconds, driftSeconds));
}

Rgba Theme::getNoteColour (int note, int lowestNote, int highestNote) const noexcept
{
    return getNoteColour (note, lowestNote, highestNote, typicalVelocity);
}

Rgba Theme::getNoteColour (int note, int lowestNote, int highestNote, float velocity) const noexcept
{
    const auto across = [&]
    {
        const auto span = juce::jmax (1, highestNote - lowestNote);
        return juce::jlimit (0.0f, 1.0f, (float) (note - lowestNote) / (float) span);
    };

    switch (colouring)
    {
        case NoteColouring::single:
            return palette[0];

        case NoteColouring::hands:
            return note < splitNote ? leftHand : rightHand;

        case NoteColouring::rainbow:
            return fromHsv (hueStart + hueSpan * across(), hueSaturation, hueBrightness);

        case NoteColouring::velocity:
            return paletteAt (palette, velocity);

        case NoteColouring::pitchClass:
            return fromHsv (hueStart + (float) (((note % 12) + 12) % 12) / 12.0f, hueSaturation, hueBrightness);

        case NoteColouring::drift:
            return getDriftColourAtStep (0.0);   // the Renderer uses the colour at the strike

        case NoteColouring::gradient:
        default:
            return paletteAt (palette, across());
    }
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

} // namespace

const char* Theme::getColouringName (NoteColouring c) noexcept
{
    switch (c)
    {
        case NoteColouring::single:     return "single";
        case NoteColouring::hands:      return "hands";
        case NoteColouring::rainbow:    return "rainbow";
        case NoteColouring::velocity:   return "velocity";
        case NoteColouring::pitchClass: return "pitchClass";
        case NoteColouring::drift:      return "drift";
        case NoteColouring::gradient:
        default:                        return "gradient";
    }
}

Theme::NoteColouring Theme::colouringFromName (const juce::String& name, NoteColouring fallback)
{
    for (auto c : allColourings)
        if (name.trim().equalsIgnoreCase (getColouringName (c)))
            return c;

    return fallback;
}

juce::var Theme::toVar() const
{
    auto* obj = new juce::DynamicObject();
    juce::var result (obj);

    obj->setProperty ("name", name);
    forEachColour (*this, [obj] (const char* key, const Rgba& c) { obj->setProperty (key, json::fromColour (c)); });
    obj->setProperty ("colouring", getColouringName (colouring));

    juce::Array<juce::var> pal;
    for (const auto& c : palette)
        pal.add (json::fromColour (c));

    obj->setProperty ("palette", pal);
    obj->setProperty ("splitNote", splitNote);
    obj->setProperty ("hueStart", json::fromFloat (hueStart));
    obj->setProperty ("hueSpan", json::fromFloat (hueSpan));
    obj->setProperty ("hueSaturation", json::fromFloat (hueSaturation));
    obj->setProperty ("hueBrightness", json::fromFloat (hueBrightness));
    obj->setProperty ("driftStops", driftStops);
    obj->setProperty ("driftWheel", driftWheel);
    obj->setProperty ("driftSeconds", json::fromFloat (driftSeconds));
    obj->setProperty ("driftReact", json::fromFloat (driftReact));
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

    t.colouring = colouringFromName (props["colouring"].toString(), t.colouring);

    if (const auto* pal = props["palette"].getArray())
    {
        for (int i = 0; i < juce::jmin (pal->size(), (int) t.palette.size()); ++i)
            json::toColour (pal->getReference (i), t.palette[static_cast<size_t> (i)]);

        // A drift palette of 2 or 3 colours: the drift uses just those.
        if (pal->size() >= minDriftStops)
            t.driftStops = juce::jmin (pal->size(), maxDriftStops);
    }

    t.splitNote = juce::roundToInt (json::toFloat (props["splitNote"], (float) t.splitNote, 0.0f, 127.0f));
    t.hueStart = json::toFloat (props["hueStart"], t.hueStart, -1.0f, 1.0f);
    t.hueSpan = json::toFloat (props["hueSpan"], t.hueSpan, -1.0f, 1.0f);
    t.hueSaturation = json::toFloat (props["hueSaturation"], t.hueSaturation, 0.0f, 1.0f);
    t.hueBrightness = json::toFloat (props["hueBrightness"], t.hueBrightness, 0.0f, 1.0f);
    t.driftStops = juce::roundToInt (json::toFloat (props["driftStops"], (float) t.driftStops,
                                                    (float) minDriftStops, (float) maxDriftStops));
    t.driftWheel = json::toBool (props["driftWheel"], t.driftWheel);
    t.driftSeconds = json::toFloat (props["driftSeconds"], t.driftSeconds, minDriftSeconds, maxDriftSeconds);
    t.driftReact = json::toFloat (props["driftReact"], t.driftReact, 0.0f, 1.0f);
    t.bloomThreshold = json::toFloat (props["bloomThreshold"], t.bloomThreshold, 0.0f, 1.0f);
    t.bloomIntensity = json::toFloat (props["bloomIntensity"], t.bloomIntensity, 0.0f, 4.0f);
    return t;
}
} // namespace glitter::render
