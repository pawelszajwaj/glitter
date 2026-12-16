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

    /** Glow size (V-008): 1 = the full wide glow (as before), smaller keeps it close to what
        glows (0 = a tight halo of a few pixels), up to 2 = wider still. */
    float bloomRadius = 1.0f;

    /** Highlight compression (V-008), 0–1. Where light stacks up past full brightness:
        0 = each colour channel rolls off on its own (as before: stacked colours drift
        towards white); 1 = the whole colour is scaled down together, so it keeps its hue
        and saturation and never turns white. In between blends the two. Only with bloom on
        (the scene is drawn in floating point there). */
    float bloomCompression = 0.0f;

    /** Glow follows the music (V-013), 0–1: 0 = steady (as before); 1 = the glow dims in quiet
        passages and swells in loud ones (strength × 0.5–1.5, from FrameContext::loudness). */
    float bloomReact = 0.0f;

    static constexpr float maxBloomRadius = 2.0f;

    /** Colours. See Theme::getBuiltInThemes(). */
    Theme theme = Theme::midnight();
};
} // namespace glitter::render
