// Element setups (V-003): one look per element, built from the element layers
// (elementSky, elementTrails, elementStrike, elementSparks). Order 200s in the F6 cycle.

#include "BuiltInSetups.h"

#include <initializer_list>
#include <utility>

namespace glitter::render
{
namespace
{
using Param = std::pair<const char*, juce::var>;

SetupLayer layer (const char* type, std::initializer_list<Param> params)
{
    SetupLayer l;
    l.type = type;

    for (const auto& [name, value] : params)
        l.params.set (name, value);

    return l;
}

Theme theme (const char* json)
{
    return Theme::fromVar (juce::JSON::parse (json));
}

//==============================================================================
Setup fire()
{
    Setup s;
    s.name = "Fire";
    s.description = "Flame-tongue trails, rising embers, heat shimmering up from the keys.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Fire",
        "backgroundTop": "#080202", "backgroundBottom": "#1a0602", "keyBed": "#0a0302", "rail": "#2a0d06",
        "colouring": "gradient", "palette": ["#ff3a0e", "#ff6a12", "#ffa020", "#ffd65a"],
        "sustained": "#ff4d7a", "hot": "#fff1cf", "bloomThreshold": 0.4, "bloomIntensity": 1.05 })");
    s.noteSpeed = 220.0f;
    s.particleAmount = 1.2f;
    s.bloomAmount = 1.3f;
    s.layers = { layer ("elementSky", { { "style", "heat" }, { "low", "#050101" }, { "high", "#2e0903" },
                                        { "accent", "#ff5410" } }),
                 layer ("elementTrails", { { "shape", "flame" }, { "width", 1.25 }, { "edge", "#8a1204" },
                                           { "glow", 0.9 }, { "motion", 1.1 } }),
                 layer ("elementStrike", { { "style", "flare" }, { "brightness", 0.6 } }),
                 layer ("elementSparks", { { "style", "embers" }, { "amount", 1.2 } }) };
    return s;
}

Setup blueFlame()
{
    Setup s;
    s.name = "Blue Flame";
    s.description = "A steady gas flame: tight blue tongues, few sparks, a cold glow below.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Blue Flame",
        "backgroundTop": "#010106", "backgroundBottom": "#04061c", "keyBed": "#020208", "rail": "#0c1036",
        "colouring": "gradient", "palette": ["#2a4bff", "#3c7dff", "#49b6ff", "#9ae8ff"],
        "sustained": "#a05cff", "hot": "#eef8ff", "bloomThreshold": 0.42, "bloomIntensity": 1.0 })");
    s.noteSpeed = 200.0f;
    s.bloomAmount = 1.2f;
    s.layers = { layer ("elementSky", { { "style", "heat" }, { "low", "#010108" }, { "high", "#070a2a" },
                                        { "accent", "#3a5cff" }, { "brightness", 0.9 }, { "speed", 0.7 } }),
                 layer ("elementTrails", { { "shape", "flame" }, { "width", 0.85 }, { "edge", "#1a0d6e" },
                                           { "motion", 0.55 }, { "speed", 1.6 }, { "glow", 1.4 } }),
                 layer ("elementStrike", { { "style", "flare" }, { "size", 0.7 }, { "duration", 0.8 } }),
                 layer ("elementSparks", { { "style", "embers" }, { "amount", 0.6 }, { "size", 0.8 },
                                           { "tint", "#bfe4ff" }, { "tintAmount", 0.4 } }) };
    return s;
}

Setup water()
{
    Setup s;
    s.name = "Water";
    s.description = "Swaying ribbons, ripples spreading from every key, bubbles, light rippling through deep water.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Water",
        "backgroundTop": "#01060f", "backgroundBottom": "#04182a", "keyBed": "#010810", "rail": "#06263a",
        "colouring": "gradient", "palette": ["#0a5bd8", "#0b8fd6", "#19c4cf", "#7fe8e0"],
        "sustained": "#6a7dff", "hot": "#e6fbff", "bloomThreshold": 0.45, "bloomIntensity": 0.9 })");
    s.noteSpeed = 150.0f;
    s.bloomAmount = 1.1f;
    s.layers = { layer ("elementSky", { { "style", "caustics" }, { "low", "#010711" }, { "high", "#08304a" },
                                        { "accent", "#4fd4ff" } }),
                 layer ("elementTrails", { { "shape", "wave" }, { "width", 1.1 }, { "speed", 0.8 } }),
                 layer ("elementStrike", { { "style", "ripple" } }),
                 layer ("elementSparks", { { "style", "bubbles" }, { "tint", "#d8f6ff" }, { "tintAmount", 0.3 } }) };
    return s;
}

Setup earth()
{
    Setup s;
    s.name = "Earth";
    s.description = "Stacked stone shards with glowing seams, grit and dust thrown up, layered rock behind.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Earth",
        "backgroundTop": "#0a0705", "backgroundBottom": "#1e150d", "keyBed": "#0c0805", "rail": "#3a2a1a",
        "colouring": "gradient", "palette": ["#7aa84a", "#c79a45", "#c06a3c", "#e0c27a"],
        "sustained": "#a0785a", "hot": "#fff0c8", "bloomThreshold": 0.5, "bloomIntensity": 0.8 })");
    s.noteSpeed = 140.0f;
    s.particleAmount = 1.1f;
    s.bloomAmount = 0.7f;
    s.layers = { layer ("elementSky", { { "style", "strata" }, { "low", "#0d0906" }, { "high", "#3a2a1a" },
                                        { "accent", "#ff8a2a" }, { "brightness", 0.9 }, { "speed", 0.6 } }),
                 layer ("elementTrails", { { "shape", "rock" }, { "width", 1.3 }, { "edge", "#4a3a2c" },
                                           { "glow", 0.8 } }),
                 layer ("elementStrike", { { "style", "quake" }, { "tint", "#d89a50" }, { "tintAmount", 0.5 } }),
                 layer ("elementSparks", { { "style", "dust" }, { "tint", "#8a7560" }, { "tintAmount", 0.55 } }) };
    return s;
}

Setup air()
{
    Setup s;
    s.name = "Air";
    s.description = "Wispy curling strands leaning downwind, sparks carried off by gusts, streaks of wind.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Air",
        "backgroundTop": "#0b1220", "backgroundBottom": "#18233a", "keyBed": "#080d16", "rail": "#24324a",
        "colouring": "gradient", "palette": ["#9fe8d8", "#bfe6ff", "#d9d4ff", "#f4f0ff"],
        "sustained": "#c49cff", "hot": "#ffffff", "bloomThreshold": 0.5, "bloomIntensity": 0.8 })");
    s.noteSpeed = 210.0f;
    s.particleAmount = 1.2f;
    s.layers = { layer ("elementSky", { { "style", "wind" }, { "low", "#0a111e" }, { "high", "#1e2b44" },
                                        { "accent", "#b8d8ff" } }),
                 layer ("elementTrails", { { "shape", "wisp" }, { "width", 1.1 }, { "motion", 1.2 }, { "lean", 1.0 } }),
                 layer ("elementStrike", { { "style", "swirl" } }),
                 layer ("elementSparks", { { "style", "gust" } }) };
    return s;
}

Setup ice()
{
    Setup s;
    s.name = "Ice";
    s.description = "Faceted crystal trails, frost spreading along the keyboard, glints falling through the cold.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Ice",
        "backgroundTop": "#02060e", "backgroundBottom": "#0a1626", "keyBed": "#02060c", "rail": "#1a3350",
        "colouring": "gradient", "palette": ["#3d8bff", "#66c4ff", "#a8e6ff", "#e6fbff"],
        "sustained": "#9a8cff", "hot": "#ffffff", "bloomThreshold": 0.45, "bloomIntensity": 0.95 })");
    s.noteSpeed = 160.0f;
    s.bloomAmount = 1.2f;
    s.layers = { layer ("elementSky", { { "style", "frost" }, { "low", "#02060e" }, { "high", "#0d1d32" },
                                        { "accent", "#9fdcff" }, { "speed", 0.8 } }),
                 layer ("elementTrails", { { "shape", "crystal" }, { "width", 1.15 }, { "edge", "#1c3d7a" } }),
                 layer ("elementStrike", { { "style", "frost" } }),
                 layer ("elementSparks", { { "style", "glints" } }) };
    return s;
}

Setup lightning()
{
    Setup s;
    s.name = "Lightning";
    s.description = "Jagged crackling trails, bolts from the sky to hard-struck keys, flashes and afterglow.";
    s.theme = theme (R"({ "base": "Midnight", "name": "Lightning",
        "backgroundTop": "#030208", "backgroundBottom": "#0c0a1c", "keyBed": "#030208", "rail": "#1e1a3a",
        "colouring": "gradient", "palette": ["#7a3cff", "#4f6bff", "#48b8ff", "#c8f0ff"],
        "sustained": "#b04cff", "hot": "#ffffff", "bloomThreshold": 0.42, "bloomIntensity": 1.1 })");
    s.noteSpeed = 320.0f;
    s.bloomAmount = 1.4f;
    s.layers = { layer ("elementSky", { { "style", "storm" }, { "low", "#030208" }, { "high", "#1c1934" },
                                        { "accent", "#b9a8ff" } }),
                 layer ("elementTrails", { { "shape", "bolt" }, { "width", 0.9 }, { "glow", 1.2 } }),
                 layer ("elementStrike", { { "style", "bolt" }, { "accent", "#8a5cff" }, { "minVelocity", 0.35 } }),
                 layer ("elementSparks", { { "style", "arcs" } }) };
    return s;
}

const BuiltInSetupRegistration fireRegistration { 200, fire };
const BuiltInSetupRegistration blueFlameRegistration { 201, blueFlame };
const BuiltInSetupRegistration waterRegistration { 210, water };
const BuiltInSetupRegistration earthRegistration { 220, earth };
const BuiltInSetupRegistration airRegistration { 230, air };
const BuiltInSetupRegistration iceRegistration { 240, ice };
const BuiltInSetupRegistration lightningRegistration { 250, lightning };
} // namespace
} // namespace glitter::render
