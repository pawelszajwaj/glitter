#include "SnowCover.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace glitter::render
{
SnowCover::SnowCover() noexcept = default;

float SnowCover::getVariation (int note) noexcept
{
    auto h = static_cast<std::uint32_t> (note) * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return 0.6f + 0.8f * (float) (h & 0xffffu) / 65535.0f;
}

void SnowCover::fill (float d) noexcept
{
    for (int n = 0; n < numNotes; ++n)
        depth[static_cast<size_t> (n)] = std::clamp (d * getVariation (n), 0.0f, 1.0f);
}

void SnowCover::update (float dt, float settleRate, float meltRate, const std::array<float, numNotes>& warmth) noexcept
{
    if (dt <= 0.0f)
        return;

    for (int n = 0; n < numNotes; ++n)
    {
        const auto i = static_cast<size_t> (n);
        auto d = depth[i];
        const float w = std::clamp (warmth[i], 0.0f, 1.0f);

        // Settling slows as the key fills up (saturates towards 1), and stops on warm keys.
        d += settleRate * getVariation (n) * (1.0f - d) * (1.0f - w) * dt;
        d -= meltRate * w * dt;
        depth[i] = std::clamp (d, 0.0f, 1.0f);
    }
}

float SnowCover::shake (int note, float fraction) noexcept
{
    if (note < 0 || note >= numNotes)
        return 0.0f;

    auto& d = depth[static_cast<size_t> (note)];
    const float removed = d * std::clamp (fraction, 0.0f, 1.0f);
    d -= removed;
    return removed;
}

float SnowCover::getDepth (int note) const noexcept
{
    return note >= 0 && note < numNotes ? depth[static_cast<size_t> (note)] : 0.0f;
}
} // namespace glitter::render
