// Palette setups (orders 510 and up, V-021): Night Prelude's quiet style (glass notes, dust, a
// light line along the keys) in three colours taken from a picture.
//
// To add a palette, add one entry to `palettes` below, with the next free order:
//   - light, middle, dark: the picture's three colours. Dark is the background and the key bed;
//     light and middle colour the notes, the dust and the light line.
//   - colouring, how light and middle share the notes:
//       "drift"     everything slowly changes between the two. The blend goes round the hue wheel,
//                   so only for two colours whose in-between hues suit the picture.
//       "gradient"  middle at the lowest key, light at the highest.
//       "hands"     middle below middle C, light from there up; never blends them.
//       "velocity"  middle when played softly, light when played hard.
//     Notes are added to the background's light, so a strongly coloured dark tints them: lower the
//     background's "brightness" and raise the notes' "fill" in the overrides (see Afterglow).
//   - overrides: JSON laid over `sharedBase`, "{}" for none. Same format as a setup file
//     (docs/SETUPS.md), except that "layers" is an object: layer type -> the params to change.
// tests/PaletteSetupTests.cpp has a table of the palettes; add a line there too.

#include "BuiltInSetups.h"
#include "JsonValues.h"

#include <array>
#include <utility>

namespace glitter::render
{
namespace
{
struct Palette
{
    int order;
    const char* name;
    const char* description;
    const char* light;
    const char* middle;
    const char* dark;
    const char* colouring;
    const char* overrides;
};

constexpr std::array palettes {
    Palette { 510, "Afterglow", "Glass notes drifting between butter yellow and raspberry, over a deep eggplant dusk.",
              "#F7D37B", "#CF386D", "#3D1C4F", "drift",
              R"({ "layers": { "background": { "brightness": 0.75 }, "glassNotes": { "fill": 0.75 },
                               "dust": { "colourLag": 15, "haze": 0.25 } } })" },

    Palette { 511, "Far Horizon", "Ultramarine bass rising to aqua treble, above one bright line of light on black.",
              "#8CEAEF", "#2E4AD1", "#090D16", "gradient",
              R"({ "layers": { "keyboard": { "rimStrength": 2.0, "rimColour": "custom", "rimCustomColour": "#8CEAEF" } } })" },

    Palette { 512, "Foxglove", "Fuchsia left hand, lime right hand, on a dark forest green.",
              "#CFF367", "#D72F92", "#04321E", "hands",
              R"({ "layers": { "background": { "brightness": 0.75 }, "glassNotes": { "fill": 0.7 }, "dust": { "haze": 0.3 } } })" },

    Palette { 513, "Night Swell", "Soft notes glow violet, loud ones break into ice blue, on a midnight sea.",
              "#CBEAFB", "#703DC6", "#16112B", "velocity",
              R"({ "theme": { "palette": ["#703DC6", "#703DC6", "#907ADA", "#CBEAFB"] } })" },

    Palette { 514, "Blue Hour", "Turquoise left hand, sunset pink right hand, after dark on midnight blue.",
              "#ED76AA", "#58B2B3", "#0C0D1A", "hands", "{}" },
};

// Night Prelude's look (CalmSetups.cpp); the colours and the rim colour come from the palette.
constexpr auto sharedBase = R"({
  "glitterSetup": 1,
  "noteSpeed": 140,
  "particleAmount": 1.6,
  "bloom": true, "bloomAmount": 0.65, "bloomRadius": 0.6, "bloomCompression": 1.0, "bloomReact": 0.3,
  "theme": { "base": "Midnight", "driftSeconds": 45, "driftReact": 0.2,
             "blackKeyTop": "#16171C", "blackKeyBottom": "#040405" },
  "layers": {
    "background": { "style": "gradient" },
    "glassNotes": { "width": 0.75, "corner": 0.35, "rim": 1.3, "rimWidth": 1.5, "fill": 0.55, "halo": 0.45,
                    "fadeZone": 0.12, "fadeTime": 4.0, "noFade": true, "pedal": "off",
                    "velocitySize": 0.0, "velocityBrightness": 0.2 },
    "dust": { "amount": 3.0, "size": 0.9, "brightness": 2.6, "life": 5.0, "rise": 65, "curl": 1.2, "sway": 0.4,
              "twinkle": 0.6, "heldColumn": true, "react": 0.8, "wisp": 0.85, "sparkle": 0.5, "trail": 0.6,
              "streaks": 0.35, "haze": 0.5, "colourLag": 0 },
    "keyboard": { "rim": true, "rimStrength": 1.5, "rimReact": 0.5, "keyGlowStyle": "glow", "glowStrength": 0.8,
                  "releaseEasing": true, "releaseFade": 0.6 }
  }
})";

juce::var parse (const char* json)
{
    auto v = juce::JSON::parse (juce::String::fromUTF8 (json));
    jassert (v.isObject());
    return v;
}

/** Copies `from`'s properties into `into`; objects are merged, everything else is replaced. */
void merge (juce::DynamicObject& into, const juce::var& from)
{
    if (auto* source = from.getDynamicObject())
        for (const auto& p : source->getProperties())
        {
            auto* target = into.getProperty (p.name).getDynamicObject();

            if (target != nullptr && p.value.isObject())
                merge (*target, p.value);
            else
                into.setProperty (p.name, p.value);
        }
}

Rgba colourOf (const char* hex)
{
    Rgba c;
    [[maybe_unused]] const bool ok = json::toColour (hex, c);
    jassert (ok);
    return c;
}

Rgba scaled (Rgba c, float k) noexcept { return { c.r * k, c.g * k, c.b * k, c.a }; }

Setup fromPalette (const Palette& p)
{
    const auto light = colourOf (p.light), middle = colourOf (p.middle), dark = colourOf (p.dark);
    const bool drifts = juce::String (p.colouring) == "drift";

    const auto root = parse (sharedBase);
    auto& setup = *root.getDynamicObject();
    auto& theme = *setup.getProperty ("theme").getDynamicObject();
    auto& layers = *setup.getProperty ("layers").getDynamicObject();

    setup.setProperty ("name", p.name);
    setup.setProperty ("description", p.description);

    // Drift loops through its stops; the other modes read four stops from low / soft to high / hard.
    theme.setProperty ("name", p.name);
    theme.setProperty ("colouring", p.colouring);
    theme.setProperty ("palette", drifts ? juce::Array<juce::var> { p.light, p.middle }
                                         : juce::Array<juce::var> { p.middle, json::fromColour (middle.interpolatedWith (light, 1.0f / 3.0f)),
                                                                    json::fromColour (middle.interpolatedWith (light, 2.0f / 3.0f)), p.light });
    theme.setProperty ("leftHand", p.middle);
    theme.setProperty ("rightHand", p.light);
    theme.setProperty ("sustained", p.middle);
    theme.setProperty ("hot", p.light);

    theme.setProperty ("backgroundTop", json::fromColour (scaled (dark, 0.5f)));
    theme.setProperty ("backgroundBottom", p.dark);
    theme.setProperty ("keyBed", p.dark);
    theme.setProperty ("rail", p.dark);

    // Dim "white" keys with a touch of the light colour, darker towards the front.
    constexpr Rgba white { 1.0f, 1.0f, 1.0f, 1.0f };
    const auto ivory = scaled (white.interpolatedWith (light, 0.15f), 0.62f);
    theme.setProperty ("whiteKeyTop", json::fromColour (ivory));
    theme.setProperty ("whiteKeyBottom", json::fromColour (ivory.interpolatedWith (dark, 0.35f)));

    // "theme" gives the line each key's own note colour; a drifting theme has one colour at a time.
    layers.getProperty ("keyboard").getDynamicObject()->setProperty ("rimColour", drifts ? "drift" : "theme");

    merge (setup, parse (p.overrides));

    // A setup lists its layers back to front, the order they have in sharedBase.
    juce::Array<juce::var> list;

    for (const auto& layer : layers.getProperties())
    {
        auto* entry = new juce::DynamicObject();
        list.add (juce::var (entry));
        entry->setProperty ("type", layer.name.toString());
        entry->setProperty ("params", layer.value);
    }

    setup.setProperty ("layers", list);

    Setup s;
    [[maybe_unused]] const auto result = Setup::fromVar (root, s);
    jassert (result.wasOk());
    return s;
}

template <size_t... i>
std::array<BuiltInSetupRegistration, sizeof...(i)> registerAll (std::index_sequence<i...>)
{
    return { BuiltInSetupRegistration { palettes[i].order, [] { return fromPalette (palettes[i]); } }... };
}

const auto registrations = registerAll (std::make_index_sequence<palettes.size()>());
} // namespace
} // namespace glitter::render
