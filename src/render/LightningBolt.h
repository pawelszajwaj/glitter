#pragma once

#include <array>
#include <cstdint>

namespace glitter::render
{
/** The shape of one lightning bolt (V-004): a jagged main channel from a start point (in
    the clouds) to an end point (a key), plus a few thinner forks that branch off it and fade
    out on the way down.

    Built by midpoint displacement into fixed arrays: generate() never allocates. The same
    seed gives the same bolt. Logic only (no GL), unit-tested.
*/
class LightningBolt
{
public:
    struct Segment
    {
        float x0, y0, x1, y1;
        float width;    // 1 = main channel at the top; forks and the lower parts are thinner
        float bright;   // 0–1
    };

    static constexpr int mainLevels = 6;                       // 2^6 = 64 main segments
    static constexpr int mainSegments = 1 << mainLevels;
    static constexpr int forkLevels = 4;                       // 16 segments per fork
    static constexpr int forkSegments = 1 << forkLevels;
    static constexpr int maxForks = 6;
    static constexpr int maxSegments = mainSegments + maxForks * forkSegments;

    /** Builds a new bolt. `jaggedness` ~0.1–0.5: sideways wander relative to the length. */
    void generate (float startX, float startY, float endX, float endY,
                   float jaggedness, int numForks, std::uint32_t seed) noexcept;

    int getNumSegments() const noexcept                     { return numSegments; }
    const Segment& getSegment (int i) const noexcept        { return segments[static_cast<size_t> (i)]; }
    const Segment* begin() const noexcept                   { return segments.data(); }
    const Segment* end() const noexcept                     { return segments.data() + numSegments; }

    /** Segments of the main channel come first: [0, getNumMainSegments()). */
    int getNumMainSegments() const noexcept                 { return numMain; }

private:
    std::array<Segment, maxSegments> segments {};
    int numSegments = 0, numMain = 0;
    std::uint32_t rng = 1;

    float random() noexcept;   // 0–1
    float randomSigned() noexcept { return random() * 2.0f - 1.0f; }

    /** Midpoint displacement between (x0,y0) and (x1,y1) into `count + 1` points. */
    template <size_t N>
    void displace (std::array<float, N>& xs, std::array<float, N>& ys, int count, float jaggedness) noexcept;
};
} // namespace glitter::render
