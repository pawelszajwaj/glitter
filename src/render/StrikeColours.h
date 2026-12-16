#pragma once

#include "Rgba.h"

#include <array>

namespace glitter::render
{
/** Remembers each strike's colour, so a note keeps the colour it was struck with for its whole
    life (V-010). With drift colouring `FrameContext::noteColours[note]` is the colour at the
    key's *latest* strike; re-striking a key would otherwise recolour its older notes still on
    screen.

    A strike is identified by its note and press time (NoteTrail::start == Key::pressTime).
    Fixed size: the last `perNote` strikes of every note; older ones fall back to the caller's
    colour. Logic only, unit-tested.
*/
class StrikeColours
{
public:
    static constexpr int numNotes = 128;
    static constexpr int perNote = 32;

    StrikeColours() noexcept;

    void record (int note, double pressTime, Rgba colour) noexcept;

    /** The colour recorded for this strike, or `fallback` if it is not (or no longer) known. */
    Rgba find (int note, double pressTime, Rgba fallback) const noexcept;

    void clear() noexcept;

private:
    struct Entry
    {
        double pressTime = 0.0;
        Rgba colour;
        bool used = false;
    };

    std::array<std::array<Entry, perNote>, numNotes> entries {};
    std::array<int, numNotes> next {};
};
} // namespace glitter::render
