#pragma once

#include "Theme.h"

namespace glitter::render
{
/** User-facing renderer settings. Plain data: the settings window (C-002) edits a copy and
    hands it to Renderer::setSettings(); the config file stores the fields.

    Frame pacing (B-005): there is no fixed frame-rate cap anywhere. With `vsync` on, the
    frame rate follows the monitor's refresh rate (60, 144, 240 Hz...); with it off, frames
    are drawn as fast as the GPU allows. All animation runs on real elapsed time, so it looks
    the same at any frame rate.
*/
struct RenderSettings
{
    /** How notes held by the sustain pedal (after the finger lifted) are drawn. */
    enum class PedalDisplay
    {
        off,    // ignore the pedal: a note ends visually when the finger lifts
        held,   // a pedal-held note looks exactly like a held key (default)
        lines   // a thinner, dimmer stem in the theme's "sustained" colour
    };

    PedalDisplay pedal = PedalDisplay::held;

    static juce::String toString (PedalDisplay p)
    {
        switch (p)
        {
            case PedalDisplay::off:   return "off";
            case PedalDisplay::lines: return "lines";
            case PedalDisplay::held:  break;
        }
        return "held";
    }

    /** "off", "held" or "lines" (case-insensitive); anything else gives held. */
    static PedalDisplay pedalDisplayFromString (const juce::String& s)
    {
        if (s.equalsIgnoreCase ("off"))   return PedalDisplay::off;
        if (s.equalsIgnoreCase ("lines")) return PedalDisplay::lines;
        return PedalDisplay::held;
    }

    /** Wait for the monitor's vertical blank before showing a frame (no tearing). */
    bool vsync = true;

    /** How fast notes rise from the keys, in logical pixels per second. */
    float noteSpeed = 190.0f;

    /** Spark amount: 0 = none, 1 = normal, up to 2 = lots. */
    float particleAmount = 1.0f;

    /** Glow around bright things (notes, sparks). Off saves GPU time on weak machines. */
    bool bloom = true;

    /** Glow strength: 0 = none, 1 = normal, up to 2 = strong. */
    float bloomAmount = 1.0f;

    /** Colours. See Theme::getBuiltInThemes(). */
    Theme theme = Theme::midnight();
};
} // namespace glitter::render
