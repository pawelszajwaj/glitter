#pragma once

#include <array>
#include <cstdint>

namespace glitter::render
{
/** The shape of one lightning bolt (V-003): a jagged main channel from a start point to an
    end point, plus a few thinner forks. Built by midpoint displacement from a seed, so the
    same seed always gives the same bolt. Fixed size, no allocation. Logic only, unit-tested.
*/
class BoltPath
{
public:
    struct Segment
    {
        float x0, y0, x1, y1;
        float width;   // 0–1: main channel 1, forks thinner towards their tips
    };

    static constexpr int mainSegments = 32;
    static constexpr int forkSegments = 8;
    static constexpr int maxForks = 4;
    static constexpr int maxSegments = mainSegments + maxForks * forkSegments;

    /** Builds a bolt from (x0, y0) to (x1, y1). `roughness` 0–1 scales the sideways kinks
        (relative to each piece's length); `forks` 0–maxForks. */
    void generate (float x0, float y0, float x1, float y1, std::uint32_t seed, float roughness, int forks) noexcept;

    int size() const noexcept                              { return count; }
    const Segment& operator[] (int index) const noexcept   { return segments[static_cast<size_t> (index)]; }
    const Segment* begin() const noexcept                  { return segments.data(); }
    const Segment* end() const noexcept                    { return segments.data() + count; }

private:
    std::array<Segment, maxSegments> segments {};
    int count = 0;
};
} // namespace glitter::render
