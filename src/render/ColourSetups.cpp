// V-002: colour setups. The same layers as the core setups (background, trails, particles),
// each with its own Theme and a few layer parameters. Order 100s: single colours 100–108,
// combined looks 120+. Original palettes.

#include "BuiltInSetups.h"

namespace glitter::render
{
namespace
{
using C = Theme::NoteColouring;

constexpr Rgba rgb (float r, float g, float b) noexcept   { return { r, g, b, 1.0f }; }

Rgba scaled (Rgba c, float m) noexcept                       { return { c.r * m, c.g * m, c.b * m, c.a }; }

/** Theme shared by every colour setup: neutral keys, a rail and key bed tinted by `accent`. */
Theme baseTheme (const juce::String& name, Rgba accent, Rgba backgroundTop, Rgba backgroundBottom)
{
    auto t = Theme::midnight();
    t.name = name;
    t.backgroundTop = backgroundTop;
    t.backgroundBottom = backgroundBottom;
    t.keyBed = rgb (0.015f, 0.015f, 0.02f).interpolatedWith (accent, 0.03f);
    t.rail = rgb (0.08f, 0.08f, 0.10f).interpolatedWith (accent, 0.30f);
    t.leftHand = t.rightHand = accent;
    return t;
}

/** One colour for every note. Brighter colours get a higher bloom threshold and less
    intensity, so they glow without washing out to white. */
Theme singleTheme (const juce::String& name, Rgba note, Rgba backgroundTop, Rgba backgroundBottom,
                   Rgba sustained, Rgba hot, float bloomThreshold, float bloomIntensity)
{
    auto t = baseTheme (name, note, backgroundTop, backgroundBottom);
    t.colouring = C::single;
    t.palette = { { note, note, note, note } };
    t.sustained = sustained;
    t.hot = hot;
    t.bloomThreshold = bloomThreshold;
    t.bloomIntensity = bloomIntensity;
    return t;
}

/** Light notes need greyer white keys, or a lit white key barely changes. */
void dimWhiteKeys (Theme& t, float amount)
{
    t.whiteKeyTop = scaled (t.whiteKeyTop, amount);
    t.whiteKeyBottom = scaled (t.whiteKeyBottom, amount);
}

Setup makeSetup (const juce::String& name, const juce::String& description, const Theme& theme)
{
    Setup s;
    s.name = name;
    s.description = description;
    s.theme = theme;
    return s;
}

//==============================================================================
// Single colours.

Setup red()
{
    auto s = makeSetup ("Red", "Glowing red trails and sparks on near-black with a hint of wine.",
                        singleTheme ("Red", rgb (1.00f, 0.20f, 0.17f), rgb (0.030f, 0.004f, 0.008f), rgb (0.090f, 0.014f, 0.022f),
                                     rgb (0.72f, 0.22f, 0.52f), rgb (1.00f, 0.84f, 0.74f), 0.40f, 1.0f));
    s.layers[1].params.set ("halo", 1.3);
    return s;
}

Setup orange()
{
    auto s = makeSetup ("Orange", "Warm orange light over a dark ember-brown sky.",
                        singleTheme ("Orange", rgb (1.00f, 0.47f, 0.10f), rgb (0.030f, 0.012f, 0.004f), rgb (0.085f, 0.034f, 0.012f),
                                     rgb (0.82f, 0.24f, 0.22f), rgb (1.00f, 0.92f, 0.76f), 0.46f, 0.9f));
    s.layers[2].params.set ("embers", 1.4);
    return s;
}

Setup gold()
{
    auto theme = singleTheme ("Gold", rgb (1.00f, 0.77f, 0.26f), rgb (0.022f, 0.016f, 0.006f), rgb (0.068f, 0.048f, 0.020f),
                              rgb (0.78f, 0.42f, 0.16f), rgb (1.00f, 0.97f, 0.86f), 0.56f, 0.72f);
    dimWhiteKeys (theme, 0.82f);
    auto s = makeSetup ("Gold", "Gilded trails and slow golden dust.", theme);
    s.bloomAmount = 0.9f;
    s.layers[1].params.set ("width", 0.8);
    s.layers[2].params.set ("embers", 1.8);
    s.layers[2].params.set ("gravity", 0.4);
    return s;
}

Setup green()
{
    return makeSetup ("Green", "Bright leaf-green light on a deep forest black.",
                      singleTheme ("Green", rgb (0.30f, 1.00f, 0.42f), rgb (0.004f, 0.024f, 0.012f), rgb (0.014f, 0.058f, 0.030f),
                                   rgb (0.14f, 0.58f, 0.56f), rgb (0.90f, 1.00f, 0.90f), 0.52f, 0.8f));
}

Setup cyan()
{
    auto s = makeSetup ("Cyan", "Clear cyan beams in cold, deep water.",
                        singleTheme ("Cyan", rgb (0.18f, 0.90f, 1.00f), rgb (0.004f, 0.020f, 0.030f), rgb (0.010f, 0.052f, 0.068f),
                                     rgb (0.26f, 0.42f, 0.95f), rgb (0.90f, 1.00f, 1.00f), 0.52f, 0.8f));
    s.layers[0].params.set ("style", "inverted");
    return s;
}

Setup blue()
{
    auto s = makeSetup ("Blue", "Saturated royal blue with a wide glow.",
                        singleTheme ("Blue", rgb (0.24f, 0.40f, 1.00f), rgb (0.006f, 0.010f, 0.040f), rgb (0.018f, 0.028f, 0.100f),
                                     rgb (0.48f, 0.30f, 0.95f), rgb (0.84f, 0.90f, 1.00f), 0.36f, 1.1f));
    s.layers[1].params.set ("halo", 1.6);
    return s;
}

Setup violet()
{
    auto s = makeSetup ("Violet", "Ultraviolet trails and drifting sparks.",
                        singleTheme ("Violet", rgb (0.62f, 0.34f, 1.00f), rgb (0.018f, 0.008f, 0.040f), rgb (0.050f, 0.020f, 0.090f),
                                     rgb (0.30f, 0.30f, 0.82f), rgb (0.96f, 0.88f, 1.00f), 0.40f, 1.0f));
    s.layers[2].params.set ("gravity", 0.3);
    s.layers[2].params.set ("embers", 1.5);
    return s;
}

Setup pink()
{
    return makeSetup ("Pink", "Hot pink light on a plum-black night.",
                      singleTheme ("Pink", rgb (1.00f, 0.36f, 0.70f), rgb (0.030f, 0.006f, 0.020f), rgb (0.080f, 0.018f, 0.054f),
                                   rgb (0.58f, 0.30f, 0.90f), rgb (1.00f, 0.90f, 0.96f), 0.45f, 0.9f));
}

Setup white()
{
    auto theme = singleTheme ("White", rgb (0.93f, 0.95f, 1.00f), rgb (0.010f, 0.010f, 0.014f), rgb (0.034f, 0.035f, 0.044f),
                              rgb (0.48f, 0.54f, 0.66f), rgb (1.00f, 1.00f, 1.00f), 0.64f, 0.5f);
    dimWhiteKeys (theme, 0.66f);
    auto s = makeSetup ("White", "Pure white light, glow held back so it stays crisp.", theme);
    s.bloomAmount = 0.8f;
    s.layers[1].params.set ("width", 0.75);
    s.layers[1].params.set ("brightness", 0.9);
    return s;
}

//==============================================================================
// Combined looks.

Setup rainbow()
{
    auto t = baseTheme ("Rainbow", rgb (0.7f, 0.5f, 1.0f), rgb (0.012f, 0.010f, 0.022f), rgb (0.036f, 0.030f, 0.056f));
    t.colouring = C::rainbow;
    t.hueStart = 0.0f;       // red at the bottom...
    t.hueSpan = 0.80f;       // ...to violet at the top
    t.hueSaturation = 0.80f;
    t.hueBrightness = 1.0f;
    t.palette = { { Theme::fromHsv (0.0f, 0.8f, 1.0f), Theme::fromHsv (0.27f, 0.8f, 1.0f),
                    Theme::fromHsv (0.53f, 0.8f, 1.0f), Theme::fromHsv (0.8f, 0.8f, 1.0f) } };
    t.sustained = rgb (0.52f, 0.48f, 0.64f);
    t.hot = rgb (1.0f, 0.98f, 0.95f);
    t.bloomThreshold = 0.50f;
    t.bloomIntensity = 0.85f;

    auto s = makeSetup ("Rainbow", "Red in the bass through to violet in the treble.", t);
    s.layers[1].params.set ("width", 0.85);
    s.layers[1].params.set ("halo", 1.3);
    return s;
}

Setup neon()
{
    auto t = baseTheme ("Neon", rgb (1.0f, 0.15f, 0.75f), rgb (0.006f, 0.004f, 0.016f), rgb (0.016f, 0.010f, 0.034f));
    t.colouring = C::gradient;
    t.palette = { { rgb (1.00f, 0.12f, 0.70f),     // magenta
                    rgb (0.58f, 0.20f, 1.00f),     // electric violet
                    rgb (0.08f, 0.90f, 1.00f),     // electric cyan
                    rgb (0.62f, 1.00f, 0.18f) } }; // acid lime
    t.sustained = rgb (0.36f, 0.22f, 0.70f);
    t.hot = rgb (1.0f, 1.0f, 1.0f);
    t.bloomThreshold = 0.34f;
    t.bloomIntensity = 1.2f;

    auto s = makeSetup ("Neon", "Thin electric tubes with a big glow, magenta to lime.", t);
    s.bloomAmount = 1.5f;
    s.layers[0].params.set ("style", "flat");
    s.layers[1].params.set ("width", 0.55);
    s.layers[1].params.set ("halo", 2.4);
    s.layers[1].params.set ("brightness", 1.2);
    s.layers[2].params.set ("bursts", 1.3);
    s.layers[2].params.set ("size", 0.7);
    return s;
}

Setup pastel()
{
    auto t = baseTheme ("Pastel", rgb (0.8f, 0.75f, 0.95f), rgb (0.075f, 0.072f, 0.105f), rgb (0.135f, 0.120f, 0.170f));
    t.colouring = C::rainbow;
    t.hueStart = 0.95f;      // soft rose at the bottom, round to lilac at the top
    t.hueSpan = 0.75f;
    t.hueSaturation = 0.36f;
    t.hueBrightness = 1.0f;
    t.palette = { { Theme::fromHsv (0.95f, 0.36f, 1.0f), Theme::fromHsv (0.2f, 0.36f, 1.0f),
                    Theme::fromHsv (0.45f, 0.36f, 1.0f), Theme::fromHsv (0.7f, 0.36f, 1.0f) } };
    t.sustained = rgb (0.62f, 0.58f, 0.76f);
    t.hot = rgb (1.0f, 0.98f, 0.97f);
    t.bloomThreshold = 0.62f;
    t.bloomIntensity = 0.5f;

    auto s = makeSetup ("Pastel", "Soft chalk colours on dusky slate, floating sparks.", t);
    s.bloomAmount = 0.8f;
    s.layers[1].params.set ("width", 1.25);
    s.layers[1].params.set ("halo", 0.8);
    s.layers[2].params.set ("bursts", 0.6);
    s.layers[2].params.set ("embers", 1.6);
    s.layers[2].params.set ("gravity", -0.25);
    s.layers[2].params.set ("flare", false);
    return s;
}

Setup warm()
{
    auto t = baseTheme ("Warm", rgb (1.0f, 0.5f, 0.2f), rgb (0.028f, 0.010f, 0.006f), rgb (0.085f, 0.036f, 0.018f));
    t.colouring = C::gradient;
    t.palette = { { rgb (0.95f, 0.16f, 0.14f),     // crimson
                    rgb (1.00f, 0.42f, 0.12f),     // orange
                    rgb (1.00f, 0.66f, 0.20f),     // amber
                    rgb (1.00f, 0.86f, 0.52f) } }; // pale gold
    t.sustained = rgb (0.70f, 0.25f, 0.40f);
    t.hot = rgb (1.0f, 0.94f, 0.82f);
    t.bloomThreshold = 0.46f;
    t.bloomIntensity = 0.9f;

    auto s = makeSetup ("Warm", "Crimson bass rising to pale gold treble, like a hearth.", t);
    s.layers[2].params.set ("embers", 1.6);
    s.layers[2].params.set ("gravity", -0.15);
    return s;
}

Setup cool()
{
    auto t = baseTheme ("Cool", rgb (0.3f, 0.6f, 1.0f), rgb (0.006f, 0.016f, 0.028f), rgb (0.020f, 0.040f, 0.070f));
    t.colouring = C::gradient;
    t.palette = { { rgb (0.20f, 0.92f, 0.72f),     // mint
                    rgb (0.24f, 0.72f, 1.00f),     // sky
                    rgb (0.34f, 0.44f, 1.00f),     // blue
                    rgb (0.66f, 0.54f, 1.00f) } }; // lavender
    t.sustained = rgb (0.30f, 0.40f, 0.62f);
    t.hot = rgb (0.90f, 0.97f, 1.00f);
    t.bloomThreshold = 0.46f;
    t.bloomIntensity = 0.9f;

    auto s = makeSetup ("Cool", "Mint, sky, blue and lavender: calm and clear.", t);
    s.layers[0].params.set ("style", "inverted");
    s.layers[1].params.set ("halo", 1.4);
    return s;
}

Setup monochrome()
{
    auto t = baseTheme ("Monochrome", rgb (0.7f, 0.7f, 0.72f), rgb (0.0f, 0.0f, 0.0f), rgb (0.020f, 0.020f, 0.022f));
    t.colouring = C::gradient;
    t.palette = { { rgb (0.42f, 0.43f, 0.46f), rgb (0.60f, 0.61f, 0.64f),
                    rgb (0.80f, 0.81f, 0.83f), rgb (0.97f, 0.97f, 0.98f) } };
    dimWhiteKeys (t, 0.62f);
    t.sustained = rgb (0.30f, 0.31f, 0.34f);
    t.hot = rgb (1.0f, 1.0f, 1.0f);
    t.bloomThreshold = 0.60f;
    t.bloomIntensity = 0.45f;

    auto s = makeSetup ("Monochrome", "Greyscale: dim silver bass to bright white treble, no flares.", t);
    s.bloomAmount = 0.8f;
    s.layers[1].params.set ("width", 0.7);
    s.layers[1].params.set ("halo", 0.6);
    s.layers[2].params.set ("flare", false);
    s.layers[2].params.set ("embers", 0.6);
    return s;
}

Setup byNote()
{
    auto t = baseTheme ("By note", rgb (0.7f, 0.7f, 0.8f), rgb (0.010f, 0.010f, 0.018f), rgb (0.032f, 0.030f, 0.048f));
    t.colouring = C::pitchClass;
    t.hueStart = 0.0f;       // C red, then round the colour wheel by semitones
    t.hueSaturation = 0.75f;
    t.hueBrightness = 1.0f;
    t.palette = { { Theme::fromHsv (0.0f, 0.75f, 1.0f), Theme::fromHsv (0.33f, 0.75f, 1.0f),
                    Theme::fromHsv (0.58f, 0.75f, 1.0f), Theme::fromHsv (0.83f, 0.75f, 1.0f) } };
    t.sustained = rgb (0.50f, 0.50f, 0.60f);
    t.hot = rgb (1.0f, 1.0f, 1.0f);
    t.bloomThreshold = 0.50f;
    t.bloomIntensity = 0.85f;

    auto s = makeSetup ("By note", "Every note name has its own colour; octaves share it (C is red).", t);
    s.layers[1].params.set ("width", 0.9);
    return s;
}

Setup byVelocity()
{
    auto t = baseTheme ("By velocity", rgb (0.6f, 0.5f, 0.9f), rgb (0.012f, 0.008f, 0.024f), rgb (0.040f, 0.026f, 0.060f));
    t.colouring = C::velocity;
    t.palette = { { rgb (0.26f, 0.34f, 1.00f),     // soft: indigo
                    rgb (0.18f, 0.86f, 0.82f),     // teal
                    rgb (1.00f, 0.70f, 0.20f),     // amber
                    rgb (1.00f, 0.22f, 0.30f) } }; // hard: scarlet
    t.sustained = rgb (0.44f, 0.36f, 0.66f);
    t.hot = rgb (1.0f, 0.97f, 0.92f);
    t.bloomThreshold = 0.44f;
    t.bloomIntensity = 0.95f;

    auto s = makeSetup ("By velocity", "Touch in colour: soft notes cool indigo, hard ones scarlet.", t);
    s.layers[2].params.set ("bursts", 1.3);
    return s;
}

const BuiltInSetupRegistration redRegistration { 100, red };
const BuiltInSetupRegistration orangeRegistration { 101, orange };
const BuiltInSetupRegistration goldRegistration { 102, gold };
const BuiltInSetupRegistration greenRegistration { 103, green };
const BuiltInSetupRegistration cyanRegistration { 104, cyan };
const BuiltInSetupRegistration blueRegistration { 105, blue };
const BuiltInSetupRegistration violetRegistration { 106, violet };
const BuiltInSetupRegistration pinkRegistration { 107, pink };
const BuiltInSetupRegistration whiteRegistration { 108, white };

const BuiltInSetupRegistration rainbowRegistration { 120, rainbow };
const BuiltInSetupRegistration neonRegistration { 121, neon };
const BuiltInSetupRegistration pastelRegistration { 122, pastel };
const BuiltInSetupRegistration warmRegistration { 123, warm };
const BuiltInSetupRegistration coolRegistration { 124, cool };
const BuiltInSetupRegistration monochromeRegistration { 125, monochrome };
const BuiltInSetupRegistration byNoteRegistration { 126, byNote };
const BuiltInSetupRegistration byVelocityRegistration { 127, byVelocity };
} // namespace
} // namespace glitter::render
