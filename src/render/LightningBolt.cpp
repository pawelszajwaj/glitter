#include "LightningBolt.h"

#include <algorithm>
#include <cmath>

namespace glitter::render
{
float LightningBolt::random() noexcept
{
    // xorshift32: tiny, deterministic, no allocation.
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (float) (rng & 0xffffffu) / (float) 0xffffffu;
}

template <size_t N>
void LightningBolt::displace (std::array<float, N>& xs, std::array<float, N>& ys, int count, float jaggedness) noexcept
{
    // Points 0 and count are set; fill in halves, quarters, ... with shrinking sideways kicks.
    const float dx = xs[static_cast<size_t> (count)] - xs[0];
    const float dy = ys[static_cast<size_t> (count)] - ys[0];
    const float length = std::sqrt (dx * dx + dy * dy);
    const float nx = length > 0.0f ? -dy / length : 1.0f;
    const float ny = length > 0.0f ? dx / length : 0.0f;
    float amount = length * jaggedness * 0.5f;

    for (int step = count; step > 1; step /= 2)
    {
        for (int i = 0; i + step <= count; i += step)
        {
            const auto a = static_cast<size_t> (i), b = static_cast<size_t> (i + step), m = static_cast<size_t> (i + step / 2);
            const float kick = randomSigned() * amount;
            xs[m] = (xs[a] + xs[b]) * 0.5f + nx * kick;
            ys[m] = (ys[a] + ys[b]) * 0.5f + ny * kick * 0.3f;   // mostly sideways: keeps it falling
        }

        amount *= 0.55f;
    }
}

void LightningBolt::generate (float startX, float startY, float endX, float endY,
                              float jaggedness, int numForks, std::uint32_t seed) noexcept
{
    rng = seed != 0 ? seed : 0x9e3779b9u;
    numSegments = 0;

    std::array<float, mainSegments + 1> xs {}, ys {};
    xs[0] = startX;   ys[0] = startY;
    xs[mainSegments] = endX;   ys[mainSegments] = endY;
    displace (xs, ys, mainSegments, jaggedness);

    // Keep the channel between its two ends vertically (a kick can't push it past them).
    const float yLo = std::min (startY, endY), yHi = std::max (startY, endY);

    for (auto& y : ys)
        y = std::clamp (y, yLo, yHi);

    for (int i = 0; i < mainSegments; ++i)
    {
        const auto a = static_cast<size_t> (i);
        const float t = (float) i / (float) mainSegments;
        segments[static_cast<size_t> (numSegments++)] = { xs[a], ys[a], xs[a + 1], ys[a + 1], 1.0f - 0.35f * t, 1.0f };
    }

    numMain = numSegments;

    // Forks: leave the main channel at a random point, head down and sideways, and fade out.
    const float totalLength = std::abs (endY - startY);
    numForks = std::clamp (numForks, 0, maxForks);

    for (int f = 0; f < numForks; ++f)
    {
        const int from = 4 + (int) (random() * (float) (mainSegments * 2 / 3));
        const auto fi = static_cast<size_t> (std::min (from, mainSegments - 1));
        const float side = randomSigned() < 0.0f ? -1.0f : 1.0f;
        const float len = totalLength * (0.12f + 0.22f * random());

        std::array<float, forkSegments + 1> fx {}, fy {};
        fx[0] = xs[fi];
        fy[0] = ys[fi];
        fx[forkSegments] = fx[0] + side * len * (0.4f + 0.6f * random());
        fy[forkSegments] = std::min (yHi, fy[0] + len);
        displace (fx, fy, forkSegments, jaggedness * 1.3f);

        const float startWidth = segments[fi].width * 0.5f;

        for (int i = 0; i < forkSegments; ++i)
        {
            const auto a = static_cast<size_t> (i);
            const float t = (float) i / (float) forkSegments;
            const float y0 = std::clamp (fy[a], yLo, yHi), y1 = std::clamp (fy[a + 1], yLo, yHi);
            segments[static_cast<size_t> (numSegments++)] = { fx[a], y0, fx[a + 1], y1,
                                                              startWidth * (1.0f - 0.7f * t), 0.75f * (1.0f - t) };
        }
    }
}
} // namespace glitter::render
