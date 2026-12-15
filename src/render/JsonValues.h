#pragma once

#include <juce_core/juce_core.h>

#include "Rgba.h"

namespace glitter::render::json
{
/** Small helpers shared by the setup / theme JSON code (V-001). Logic only.

    Numbers are written in the shortest form that reads back as the same float, so
    0.02f is written as 0.02, not 0.0199999995529651.
    Colours are written as [r, g, b, a] floats (exact round trip) and read from either
    that form ([r, g, b] also accepted, alpha 1) or a "#RRGGBB" / "#RRGGBBAA" string.
*/
juce::var fromFloat (float value);

/** The number in `v` (int, double, bool or a numeric string), clamped; `fallback` if `v`
    holds no number. */
float toFloat (const juce::var& v, float fallback, float minValue, float maxValue);

/** `v` as a bool (true/false, or a number: non-zero = true); `fallback` otherwise. */
bool toBool (const juce::var& v, bool fallback);

juce::var fromColour (Rgba colour);

/** Reads a colour. Returns false (and leaves `out` alone) if `v` is not a colour. */
bool toColour (const juce::var& v, Rgba& out);
} // namespace glitter::render::json
