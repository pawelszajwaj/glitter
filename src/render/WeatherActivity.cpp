#include "WeatherActivity.h"

#include <algorithm>
#include <cmath>

namespace glitter::render
{
void WeatherActivity::strike (float velocity) noexcept
{
    energy += std::clamp (velocity, 0.0f, 1.0f);
}

void WeatherActivity::update (float dt, int numSounding) noexcept
{
    if (dt <= 0.0f)
        return;

    energy *= std::exp2 (-dt / energyHalfLife);

    // About 4 firm strikes in the last second, or 10 held notes, is "playing hard".
    const float drive = energy * 0.35f + (float) std::max (0, numSounding) * 0.06f;
    const float target = 1.0f - std::exp (-drive);

    const float tau = target > level ? riseTime : fallTime;
    level = target + (level - target) * std::exp (-dt / tau);
    level = std::clamp (level, 0.0f, 1.0f);
}
} // namespace glitter::render
