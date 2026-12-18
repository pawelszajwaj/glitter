// Calm setups (order 500s): slow, quiet looks built from the Phase 4 layers (glassNotes, dust,
// keyboard rim and soft key glow, drift colouring, soft bloom). Original palettes.
//
// V-017 Night Prelude: a black screen, small glass pills in one slowly drifting colour
// (violet-blue -> green -> gold -> aqua-teal), fine dust wisps and a thin light line along the
// keys. Tuned against reference frames by eye and by pixel measurements (docs/VISUAL-DIRECTION.md,
// "Experiment: recreate the Prelude No. 24 look").

#include "BuiltInSetups.h"

namespace glitter::render
{
namespace
{
/** A built-in written as setup JSON (the same format as a user's file, docs/SETUPS.md), so it
    can be copied into the setups folder and tweaked by hand. */
Setup fromJson (const char* json)
{
    Setup s;
    [[maybe_unused]] const auto result = Setup::fromJson (juce::String::fromUTF8 (json), s);
    jassert (result.wasOk());
    return s;
}

Setup nightPrelude()
{
    // noteSpeed 140: the user's choice (2026-12-18), about half the reference video's pace (285).
    // Keys take ~20 % of a 16:9 window. Pill middle ~ 83 % of the rim and width ~ 0.87
    // of a white key (velocity no longer changes it), as measured on the reference frames.
    // V-018: notes stay bright all the way up (noFade) and end at the finger release whatever
    // the app's pedal display (pedal "off": the video's pills stay short under the pedal);
    // velocity barely changes brightness and not the width (the video's pills are uniform).
    return fromJson (R"({
      "glitterSetup": 1,
      "name": "Night Prelude",
      "description": "Small glass notes in one slowly drifting colour on black, fine dust wisps, a thin light line along the keys.",
      "noteSpeed": 140,
      "particleAmount": 1.6,
      "bloom": true, "bloomAmount": 0.65, "bloomRadius": 0.6, "bloomCompression": 1.0, "bloomReact": 0.3,
      "theme": { "base": "Midnight", "name": "Night Prelude", "colouring": "drift",
                 "palette": ["#6B63FF", "#6CFF8A", "#FFCC4A", "#5FF2D8"], "driftSeconds": 45, "driftReact": 0.2,
                 "backgroundTop": "#000000", "backgroundBottom": "#000000", "keyBed": "#000000",
                 "whiteKeyTop": "#96A0B2", "whiteKeyBottom": "#64708E",
                 "blackKeyTop": "#16171C", "blackKeyBottom": "#040405" },
      "layers": [
        { "type": "background", "params": { "style": "flat" } },
        { "type": "glassNotes", "params": { "width": 0.75, "corner": 0.35, "rim": 1.3, "rimWidth": 1.5,
                                            "fill": 0.55, "halo": 0.45, "fadeZone": 0.12, "fadeTime": 4.0,
                                            "noFade": true, "pedal": "off",
                                            "velocitySize": 0.0, "velocityBrightness": 0.2 } },
        { "type": "dust", "params": { "amount": 3.0, "size": 0.9, "brightness": 2.6, "life": 5.0, "rise": 65,
                                      "curl": 1.2, "sway": 0.4, "twinkle": 0.6, "heldColumn": true, "react": 0.8,
                                      "wisp": 0.85, "sparkle": 0.5, "trail": 0.6, "streaks": 0.35, "haze": 0.5,
                                      "colourLag": 15 } },
        { "type": "keyboard", "params": { "rim": true, "rimStrength": 1.5, "rimColour": "drift", "rimReact": 0.5,
                                          "keyGlowStyle": "glow", "glowStrength": 0.8,
                                          "releaseEasing": true, "releaseFade": 0.6 } }
      ]
    })");
}

const BuiltInSetupRegistration nightPreludeRegistration { 500, nightPrelude };
} // namespace
} // namespace glitter::render
