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
                  not hand detection);
      - rainbow:  a hue sweep across the visible keyboard: the lowest key has hue `hueStart`,
                  the highest `hueStart + hueSpan` (in turns, 1 = the whole colour wheel;
                  a negative span runs the other way), at `hueSaturation` / `hueBrightness`;
      - velocity: how hard the key was struck: softest = palette[0], hardest = palette[3],
                  through palette[1] and [2]. Needs the velocity (the 4-argument
                  getNoteColour); without it, a typical velocity is assumed;
      - pitchClass: each of the 12 note names has its own colour, octaves share it: the
                  colour wheel split in 12, C at `hueStart`, going up by semitones, at
                  `hueSaturation` / `hueBrightness`.
    isVelocityDependent() says whether the note colour changes with the velocity.
*/
struct Theme
{
    enum class NoteColouring
    {
        single,
        gradient,
        hands,
        rainbow,      // V-002
        velocity,     // V-002
        pitchClass    // V-002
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

    // Hue wheel for rainbow and pitchClass (all 0–1; hue in turns, 0 = red).
    float hueStart = 0.0f;              // rainbow: hue at the lowest key; pitchClass: hue of C
    float hueSpan = 0.8f;               // rainbow only, -1–1: red to violet by default
    float hueSaturation = 0.8f;
    float hueBrightness = 1.0f;

    // Glow.
    float bloomThreshold = 0.45f;       // brightness where glow starts
    float bloomIntensity = 0.9f;        // multiplied by RenderSettings::bloomAmount

    /** Colour of a note, given the visible key range (for gradients and rainbow).
        For `velocity` colouring this assumes `typicalVelocity`. */
    Rgba getNoteColour (int note, int lowestNote, int highestNote) const noexcept;

    /** Same, with the velocity (0–1) of the note's latest strike, for `velocity` colouring.
        Other modes ignore it. Cheap, no allocation: fine per note per frame. */
    Rgba getNoteColour (int note, int lowestNote, int highestNote, float velocity) const noexcept;

    /** True if getNoteColour() depends on the velocity (colouring == velocity). */
    bool isVelocityDependent() const noexcept      { return colouring == NoteColouring::velocity; }

    static constexpr float typicalVelocity = 0.6f;

    /** A colour from a hue wheel position (turns, wraps), saturation
        and brightness (value), all 0–1. */
    static Rgba fromHsv (float hue, float saturation, float value) noexcept;

    /** Every colouring mode, in menu order, and its JSON / display name. */
    static constexpr std::array<NoteColouring, 6> allColourings { NoteColouring::single, NoteColouring::gradient,
                                                                  NoteColouring::hands, NoteColouring::rainbow,
                                                                  NoteColouring::velocity, NoteColouring::pitchClass };
    static const char* getColouringName (NoteColouring) noexcept;      // "single", "pitchClass", ...
    static NoteColouring colouringFromName (const juce::String& name, NoteColouring fallback);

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
    // colouring is "single" / "gradient" / "hands" / "rainbow" / "velocity" / "pitchClass";
    // palette is an array of 4 colours; hueStart, hueSpan, hueSaturation, hueBrightness.

    /** Every field, so toVar() -> fromVar() gives back an identical theme. */
    juce::var toVar() const;

    /** Reads a theme: either a built-in theme's name ("Aurora"), or an object whose
        optional "base" names the built-in theme that missing fields come from (default
        Midnight). Unknown keys and values of the wrong type are ignored. */
    static Theme fromVar (const juce::var& v);

    bool operator== (const Theme&) const = default;
};
} // namespace glitter::render
