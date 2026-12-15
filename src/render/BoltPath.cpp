#include "BoltPath.h"

#include <cmath>

namespace glitter::render
{
namespace
{
/** xorshift32: tiny, deterministic, good enough for kinks. */
struct Rng
{
    std::uint32_t state;

    explicit Rng (std::uint32_t seed) noexcept : state (seed != 0 ? seed : 0x9e3779b9u) {}

    float next() noexcept   // 0..1
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float) (state >> 8) * (1.0f / 16777216.0f);
    }

    float range (float lo, float hi) noexcept   { return lo + (hi - lo) * next(); }
};

/** Midpoint displacement between points[0] and points[n] (n a power of two). */
template <size_t N>
void displace (std::array<float, N>& xs, std::array<float, N>& ys, int n, float roughness, Rng& rng) noexcept
{
    for (int step = n; step > 1; step /= 2)
    {
        for (int i = step / 2; i < n; i += step)
        {
            const auto a = static_cast<size_t> (i - step / 2), b = static_cast<size_t> (i + step / 2);
            const auto m = static_cast<size_t> (i);
            const float dx = xs[b] - xs[a], dy = ys[b] - ys[a];
            const float len = std::sqrt (dx * dx + dy * dy);
            const float offset = rng.range (-1.0f, 1.0f) * roughness * len * 0.5f;
            const float px = len > 1.0e-6f ? -dy / len : 0.0f;
            const float py = len > 1.0e-6f ? dx / len : 0.0f;
            xs[m] = (xs[a] + xs[b]) * 0.5f + px * offset;
            ys[m] = (ys[a] + ys[b]) * 0.5f + py * offset;
        }
    }
}
} // namespace

void BoltPath::generate (float x0, float y0, float x1, float y1, std::uint32_t seed, float roughness, int forks) noexcept
{
    count = 0;
    Rng rng (seed * 2654435761u + 1u);
    roughness = roughness < 0.0f ? 0.0f : (roughness > 1.0f ? 1.0f : roughness);

    std::array<float, mainSegments + 1> xs {}, ys {};
    xs[0] = x0;  ys[0] = y0;
    xs[mainSegments] = x1;  ys[mainSegments] = y1;
    displace (xs, ys, mainSegments, roughness, rng);

    for (size_t i = 0; i < (size_t) mainSegments; ++i)
        segments[static_cast<size_t> (count++)] = { xs[i], ys[i], xs[i + 1], ys[i + 1], 1.0f };

    forks = forks < 0 ? 0 : (forks > maxForks ? maxForks : forks);
    const float dx = x1 - x0, dy = y1 - y0;
    const float length = std::sqrt (dx * dx + dy * dy);

    for (int f = 0; f < forks; ++f)
    {
        // A fork leaves the channel somewhere in its upper two thirds and heads off at an angle,
        // roughly in the bolt's direction.
        const auto from = static_cast<size_t> (rng.range (3.0f, (float) mainSegments * 0.7f));
        const float bx = xs[from], by = ys[from];
        const float side = rng.next() < 0.5f ? -1.0f : 1.0f;
        const float angle = side * rng.range (0.35f, 0.9f);
        const float forkLength = length * rng.range (0.12f, 0.3f);
        const float ux = length > 1.0e-6f ? dx / length : 0.0f;
        const float uy = length > 1.0e-6f ? dy / length : 1.0f;
        const float c = std::cos (angle), s = std::sin (angle);
        const float ex = bx + (ux * c - uy * s) * forkLength;
        const float ey = by + (ux * s + uy * c) * forkLength;

        std::array<float, forkSegments + 1> fx {}, fy {};
        fx[0] = bx;  fy[0] = by;
        fx[forkSegments] = ex;  fy[forkSegments] = ey;
        displace (fx, fy, forkSegments, roughness, rng);

        for (size_t i = 0; i < (size_t) forkSegments; ++i)
        {
            const float w = 0.55f * (1.0f - (float) i / (float) forkSegments) + 0.1f;
            segments[static_cast<size_t> (count++)] = { fx[i], fy[i], fx[i + 1], fy[i + 1], w };
        }
    }
}
} // namespace glitter::render
