#include "DriftClock.h"

#include <cmath>

namespace glitter::render
{
float DriftClock::getLoudness() const noexcept
{
    return juce::jlimit (0.0f, 1.0f, level / loudLevel);
}

float DriftClock::getSpeed (const Theme& theme) const noexcept
{
    return 1.0f + maxReactBoost * juce::jlimit (0.0f, 1.0f, theme.driftReact) * getLoudness();
}

void DriftClock::advance (const Theme& theme, double deltaTime, float struckVelocity) noexcept
{
    const auto dt = juce::jmax (0.0, deltaTime);

    // Leaky integrator: a steady rate of R velocity per second settles at level R.
    level = level * (float) std::exp (-dt / (double) smoothingSeconds)
          + juce::jmax (0.0f, struckVelocity) / smoothingSeconds;

    const auto seconds = (double) juce::jlimit (Theme::minDriftSeconds, Theme::maxDriftSeconds, theme.driftSeconds);
    const auto loop = (double) theme.getDriftLoopSteps();

    step = std::fmod (step + dt / seconds * (double) getSpeed (theme), loop);

    if (step < 0.0)
        step += loop;
}
} // namespace glitter::render
