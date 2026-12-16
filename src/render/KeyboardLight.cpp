#include "KeyboardLight.h"

#include <algorithm>
#include <cmath>

namespace glitter::render
{
float KeyboardLight::unitPixels (float scale, float viewHeight) noexcept
{
    return std::max ({ 1.0f, scale, viewHeight / 1080.0f });
}

float KeyboardLight::musicFactor (float react, float loudness) noexcept
{
    return std::max (0.1f, 1.0f + react * (1.2f * loudness - 0.6f));
}

float KeyboardLight::rimBoost (float dx, float spread, float amount) noexcept
{
    if (amount <= 0.0f || spread <= 0.0f)
        return 0.0f;

    const float d = dx / spread;
    return amount * std::exp (-d * d);
}

float KeyboardLight::combineBoosts (float sum) noexcept
{
    // Soft knee: 1:1 up to 0.75, then eases towards 1.5.
    if (sum <= 0.75f)
        return std::max (0.0f, sum);

    return 0.75f + 0.75f * (1.0f - std::exp (-(sum - 0.75f) / 0.75f));
}

Rgba KeyboardLight::paleTint (Rgba colour, float tint) noexcept
{
    const Rgba white { 1.0f, 1.0f, 1.0f, 1.0f };
    return white.interpolatedWith (colour.withAlpha (1.0f), std::clamp (tint, 0.0f, 1.0f));
}

float KeyboardLight::spillFalloff (float t) noexcept
{
    const float u = std::clamp (t, 0.0f, 1.0f);
    return 1.0f - u * u * (3.0f - 2.0f * u);
}

Rgba KeyboardLight::scaled (Rgba colour, float intensity) noexcept
{
    const float k = std::max (0.0f, intensity);
    return { colour.r * k, colour.g * k, colour.b * k, 1.0f };
}
} // namespace glitter::render
