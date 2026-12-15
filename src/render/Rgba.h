#pragma once

namespace glitter::render
{
/** Straight-alpha RGBA colour, 0–1 floats, as the GPU wants it. Plain data, no JUCE. */
struct Rgba
{
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f;

    constexpr Rgba withAlpha (float newAlpha) const noexcept       { return { r, g, b, newAlpha }; }
    constexpr Rgba withMultipliedAlpha (float m) const noexcept    { return { r, g, b, a * m }; }

    /** Linear blend: 0 = this, 1 = other. */
    constexpr Rgba interpolatedWith (const Rgba& o, float t) const noexcept
    {
        return { r + (o.r - r) * t, g + (o.g - g) * t, b + (o.b - b) * t, a + (o.a - a) * t };
    }

    constexpr bool operator== (const Rgba&) const noexcept = default;
};
} // namespace glitter::render
