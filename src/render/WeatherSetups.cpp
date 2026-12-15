// Built-in weather setups (V-004): Rain, Snow, Thunderstorm, Fog, Sunrise.
// Order range 300s (see BuiltInSetups.h). Layers: SkyLayer, CloudLayer, RainLayer, SnowLayer,
// SnowCapLayer, LightningLayer, FogLayer, MotesLayer, plus the standard trails / particles.

#include "BuiltInSetups.h"

#include <initializer_list>
#include <utility>

namespace glitter::render
{
namespace
{
using Params = std::initializer_list<std::pair<const char*, juce::var>>;

SetupLayer layer (const char* type, Params params, bool overlay = false)
{
    SetupLayer l;
    l.type = type;
    l.overlay = overlay;

    for (const auto& [name, value] : params)
        l.params.set (name, value);

    return l;
}

Theme theme (const char* json)
{
    return Theme::fromVar (juce::JSON::parse (juce::String (json)));
}

//==============================================================================
/** Night rain over a city: a steel-blue sky, low clouds, slanted streaks that splash on the
    keyboard line and pick up the colours of the notes they fall through. */
Setup rain()
{
    Setup s;
    s.name = "Rain";
    s.description = "Slanted rain on a dark blue night; splashes and ripples where you play, heavier as you play harder.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Rain",
                          "palette": [ "#3d9dff", "#45d0e8", "#79e3c6", "#b6a6ff" ],
                          "hot": "#e8f6ff" })");
    s.noteSpeed = 210.0f;
    s.particleAmount = 0.8f;
    s.bloomAmount = 1.1f;
    s.layers = {
        layer ("sky", { { "top", "#04070e" }, { "horizon", "#131c2a" },
                        { "topLit", "#0a1322" }, { "horizonLit", "#22334a" }, { "react", 0.8 } }),
        layer ("clouds", { { "cover", 0.55 }, { "height", 0.32 }, { "speed", 0.8 },
                           { "colour", "#1a2231c8" }, { "lit", "#4c5f7a" }, { "flash", 0.0 } }),
        layer ("trails", { { "width", 0.7 }, { "halo", 1.4 } }),
        layer ("rain", { { "density", 1.2 }, { "react", 1.2 }, { "wind", 0.35 } }),
        layer ("particles", { { "bursts", 0.35 }, { "embers", 0.15 }, { "gravity", 2.0 }, { "speed", 0.8 } }),
    };
    return s;
}

/** A still winter night: stars, slow flakes at three depths, snow lying on the keys that
    melts where you play and puffs up on hard strikes. */
Setup snow()
{
    Setup s;
    s.name = "Snow";
    s.description = "Snow falling under the stars; it settles on the keys and melts where you play.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Snow",
                          "palette": [ "#7fb4ff", "#a9d6ff", "#d9f0ff", "#eadcff" ],
                          "hot": "#ffffff", "bloomThreshold": 0.5 })");
    s.noteSpeed = 140.0f;
    s.particleAmount = 0.6f;
    s.bloomAmount = 1.2f;
    s.layers = {
        layer ("sky", { { "top", "#02040b" }, { "horizon", "#0f1a2f" },
                        { "topLit", "#0a1430" }, { "horizonLit", "#2b3d60" }, { "react", 0.7 }, { "stars", 1.0 } }),
        layer ("trails", { { "width", 0.8 }, { "halo", 2.0 }, { "brightness", 0.9 }, { "fadeZone", 0.7 } }),
        layer ("snow", { { "density", 1.1 } }),
        layer ("particles", { { "bursts", 0.25 }, { "embers", 0.5 }, { "gravity", -0.2 }, { "speed", 0.5 }, { "flare", false } }),
        layer ("snowCap", {}, true),
    };
    return s;
}

/** Heavy weather: low churning clouds, wind-driven rain, lightning striking the keys you hit
    hard, a white flash over the sky and distant flickers when it's quiet. */
Setup thunderstorm()
{
    Setup s;
    s.name = "Thunderstorm";
    s.description = "Dark storm clouds and driving rain; hit a key hard and lightning strikes it.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Thunderstorm",
                          "palette": [ "#6a5cff", "#8e7cff", "#b9a3ff", "#e4d9ff" ],
                          "hot": "#ffffff", "bloomIntensity": 1.1 })");
    s.noteSpeed = 230.0f;
    s.bloomAmount = 1.4f;
    s.layers = {
        layer ("sky", { { "top", "#030308" }, { "horizon", "#0e0d1a" },
                        { "topLit", "#0e0b20" }, { "horizonLit", "#271f3d" }, { "react", 0.6 } }),
        layer ("clouds", { { "cover", 1.0 }, { "height", 0.5 }, { "speed", 2.2 }, { "size", 1.2 },
                           { "colour", "#11121ee6" }, { "lit", "#3a3956" }, { "flash", 1.2 }, { "threshold", 0.55 } }),
        layer ("trails", { { "width", 0.8 }, { "halo", 1.2 } }),
        layer ("rain", { { "density", 2.0 }, { "react", 1.0 }, { "wind", 0.9 }, { "speed", 1.3 },
                         { "length", 1.5 }, { "colour", "#9fb0d670" }, { "tint", 0.4 } }),
        layer ("lightning", { { "threshold", 0.55 } }),
        layer ("particles", { { "bursts", 0.8 }, { "embers", 0.3 }, { "gravity", 1.6 } }),
    };
    return s;
}

/** A misty night with lanterns: warm notes glow through slow grey mist and part it. */
Setup fog()
{
    Setup s;
    s.name = "Fog";
    s.description = "Slow mist drifting over the keys; the notes glow inside it like lanterns and push it aside.";
    s.theme = theme (R"({ "base": "Dusk", "name": "Fog",
                          "palette": [ "#ffb347", "#ffcf73", "#ff9f7a", "#ffe0b0" ],
                          "hot": "#fff4e0", "bloomThreshold": 0.4 })");
    s.noteSpeed = 110.0f;
    s.particleAmount = 0.6f;
    s.bloomAmount = 1.3f;
    s.layers = {
        layer ("sky", { { "top", "#0a0e11" }, { "horizon", "#283035" },
                        { "topLit", "#12191d" }, { "horizonLit", "#3a4347" }, { "react", 0.5 } }),
        layer ("trails", { { "width", 1.3 }, { "halo", 3.0 }, { "brightness", 0.85 }, { "fadeZone", 0.9 } }),
        layer ("particles", { { "bursts", 0.2 }, { "embers", 0.6 }, { "gravity", -0.3 }, { "speed", 0.4 }, { "flare", false } }),
        layer ("fog", { { "density", 1.1 }, { "height", 0.7 }, { "colour", "#a7b3ba3c" } }),
    };
    return s;
}

/** Dawn: an indigo-to-rose sky that turns gold and blue as you play, a sun that climbs and
    pulses with the music, slow rays and warm dust motes floating in the light. */
Setup sunrise()
{
    Setup s;
    s.name = "Sunrise";
    s.description = "A dawn sky that brightens as you play; the sun climbs, rays turn, warm dust floats in the light.";
    s.theme = theme (R"({ "base": "Dusk", "name": "Sunrise",
                          "palette": [ "#ff6f61", "#ff9e57", "#ffcc66", "#fff0b8" ],
                          "hot": "#fff8e8", "bloomThreshold": 0.72 })");
    s.noteSpeed = 170.0f;
    s.bloomAmount = 0.9f;
    s.layers = {
        layer ("sky", { { "top", "#0e0a26" }, { "horizon", "#5c2a48" },
                        { "topLit", "#1d3a6c" }, { "horizonLit", "#b8664a" }, { "react", 0.85 },
                        { "stars", 0.35 }, { "sun", true }, { "sunColour", "#ffcf87" },
                        { "sunX", 0.68 }, { "sunHeight", 0.06 }, { "sunRise", 0.45 }, { "rays", 0.7 } }),
        layer ("trails", { { "width", 0.9 }, { "halo", 1.8 }, { "brightness", 1.1 } }),
        layer ("motes", { { "density", 1.0 }, { "colour", "#ffd29a99" } }),
        layer ("particles", { { "bursts", 0.6 }, { "embers", 1.5 }, { "gravity", -0.5 }, { "speed", 0.7 } }),
    };
    return s;
}

const BuiltInSetupRegistration rainRegistration { 300, rain };
const BuiltInSetupRegistration snowRegistration { 301, snow };
const BuiltInSetupRegistration thunderstormRegistration { 302, thunderstorm };
const BuiltInSetupRegistration fogRegistration { 303, fog };
const BuiltInSetupRegistration sunriseRegistration { 304, sunrise };
} // namespace
} // namespace glitter::render
