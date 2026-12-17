#pragma once

#include "Rgba.h"

#include <array>

namespace glitter::render
{
/** A short memory of a colour over time (V-019), so dust can take the drift colour from a few
    seconds ago (`colourLag`). Fixed ring of samples taken every `step` seconds; never
    allocates. Logic only, unit-tested. Render thread only. */
class ColourHistory
{
public:
    static constexpr int capacity = 256;
    static constexpr double step = 0.1;   // seconds between samples: keeps 25 s

    /** Longest lag that can be looked up (older times return the oldest sample). */
    static constexpr double span() noexcept   { return step * (capacity - 1); }

    /** Records `colour` at `time` (seconds, rising). Samples closer than `step` to the last
        stored one are skipped; a time going backwards restarts the history. */
    void push (double time, const Rgba& colour) noexcept;

    /** The colour at `time`, linearly blended between samples. Before the oldest sample: the
        oldest; after the newest: the newest. Empty: `fallback`. */
    Rgba at (double time, const Rgba& fallback) const noexcept;

    void clear() noexcept   { count = 0; }
    int size() const noexcept   { return count; }

private:
    struct Sample
    {
        double time = 0.0;
        Rgba colour;
    };

    std::array<Sample, capacity> samples {};
    int newest = -1, count = 0;

    const Sample& get (int age) const noexcept   // 0 = newest
    {
        return samples[static_cast<size_t> ((newest - age + capacity) % capacity)];
    }
};
} // namespace glitter::render
