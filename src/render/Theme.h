#pragma once

#include <juce_core/juce_core.h>

#include "Rgba.h"

#include <array>

namespace glitter::render
{
/** Every colour Glitter draws with (B-004). Plain data: the settings window (C-002) picks
    one of getBuiltInThemes() or edits a copy, and passes it in RenderSettings::theme; the
    config file can store the fields. Logic only (no GL), unit-tested.

    Note colours (trails, sparks, lit keys) come from `colouring`:
      - single:   every note uses palette[0];
      - gradient: palette[0] at the lowest visible key blending through palette[1], [2] to
                  palette[3] at the highest;
      - hands:    notes below `splitNote` use leftHand, the rest rightHand (a fixed split,
                  not hand detection).
*/
struct Theme
{
    enum class NoteColouring
    {
        single,
        gradient,
        hands
    };

    juce::String name;

    // Background, top to bottom of the window.
    Rgba backgroundTop, backgroundBottom;

    // Keyboard.
    Rgba whiteKeyTop, whiteKeyBottom;
    Rgba blackKeyTop, blackKeyBottom;
    Rgba keyBed, rail;

    // Notes.
    NoteColouring colouring = NoteColouring::gradient;
    std::array<Rgba, 4> palette {};
    int splitNote = 60;                 // middle C
    Rgba leftHand, rightHand;
    Rgba sustained;                     // pedal-held notes with RenderSettings::PedalDisplay::lines
    Rgba hot;                           // white-hot: trail cores, fresh sparks

    // Glow.
    float bloomThreshold = 0.45f;       // brightness where glow starts
    float bloomIntensity = 0.9f;        // multiplied by RenderSettings::bloomAmount

    /** Colour of a note, given the visible key range (for gradients). */
    Rgba getNoteColour (int note, int lowestNote, int highestNote) const noexcept;

    // Built-in themes (original designs).
    static Theme midnight();   // default: deep navy, ice-blue notes, violet pedal
    static Theme aurora();     // green-teal-violet-pink across the keyboard
    static Theme dusk();       // warm: amber left hand, rose right hand
    static Theme mono();       // clean white light on black, restrained glow (OBS-friendly)

    static constexpr int numBuiltInThemes = 4;

    /** Every built-in theme, default first. */
    static std::array<Theme, numBuiltInThemes> getBuiltInThemes();

    /** The built-in theme with this name (case-insensitive), or midnight() if none matches. */
    static Theme getBuiltInTheme (const juce::String& name);

    // JSON (V-001), used by setups. Colours are [r, g, b, a] floats or "#RRGGBB(AA)";
    // colouring is "single" / "gradient" / "hands"; palette is an array of 4 colours.

    /** Every field, so toVar() -> fromVar() gives back an identical theme. */
    juce::var toVar() const;

    /** Reads a theme: either a built-in theme's name ("Aurora"), or an object whose
        optional "base" names the built-in theme that missing fields come from (default
        Midnight). Unknown keys and values of the wrong type are ignored. */
    static Theme fromVar (const juce::var& v);

    bool operator== (const Theme&) const = default;
};
} // namespace glitter::render
