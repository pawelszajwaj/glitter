#pragma once

#include <array>

namespace glitter::render
{
/** Snow lying on the keys (V-004): a depth 0–1 per note.

    Snow settles at a steady rate (each key a little different, so the cover looks natural)
    and saturates towards 1; it melts off keys that are warm (pressed or pedal-held), and a
    strike shakes part of it off at once (the layer throws that amount up as puffs).

    Logic only (no GL), unit-tested, no allocation.
*/
class SnowCover
{
public:
    static constexpr int numNotes = 128;

    SnowCover() noexcept;

    /** Sets every key to `depth` (times its own variation), e.g. to start with some snow. */
    void fill (float depth) noexcept;

    /** Advances `dt` seconds. `settleRate`: depth per second on a bare key; `meltRate`: depth
        per second on a fully warm key; `warmth[n]` 0–1 per note. */
    void update (float dt, float settleRate, float meltRate, const std::array<float, numNotes>& warmth) noexcept;

    /** A strike: removes `fraction` of the key's snow and returns how much came off. */
    float shake (int note, float fraction) noexcept;

    float getDepth (int note) const noexcept;

    /** 0.6–1.4: how fast snow builds up on this key, fixed per note. */
    static float getVariation (int note) noexcept;

private:
    std::array<float, numNotes> depth {};
};
} // namespace glitter::render
