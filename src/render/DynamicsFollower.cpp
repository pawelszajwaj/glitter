#include "DynamicsFollower.h"

#include <algorithm>
#include <cmath>

namespace glitter::render
{
namespace
{
/** One-pole step towards `to` with time constant `seconds`. */
float approach (float from, float to, float dt, float seconds) noexcept
{
    return from + (to - from) * (1.0f - std::exp (-dt / seconds));
}
} // namespace

void DynamicsFollower::update (double deltaTime, float struckVelocity, float soundingVelocity, bool pedalDown) noexcept
{
    const auto dt = static_cast<float> (std::clamp (deltaTime, 0.0, 0.25));

    // Leaky sum of strikes: each strike adds velocity / memory, the sum decays with the same
    // time constant, so steady playing of r velocity per second settles at r.
    rate = rate * std::exp (-dt / rateMemory) + std::max (0.0f, struckVelocity) / rateMemory;

    const float x = rate / loudRate + soundingShare * std::max (0.0f, soundingVelocity);
    target = 1.0f - std::exp (-x);

    if (dt > 0.0f)
    {
        loudness = approach (loudness, target, dt, target > loudness ? attackSeconds : releaseSeconds);
        pedal = approach (pedal, pedalDown ? 1.0f : 0.0f, dt, pedalSeconds);
    }

    loudness = std::clamp (loudness, 0.0f, 1.0f);
    pedal = std::clamp (pedal, 0.0f, 1.0f);
}
} // namespace glitter::render
