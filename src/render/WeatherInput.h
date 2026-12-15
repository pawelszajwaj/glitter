#pragma once

#include "RenderLayer.h"
#include "WeatherActivity.h"

#include <array>
#include <cstdint>

namespace glitter::render
{
/** What the weather layers need to know about the playing, worked out once per frame
    (V-004): new strikes, a smoothed "warmth" per key (pedal-aware), the overall activity,
    and a light field across the screen width (how much light the sounding notes throw up
    at each x, and in which colour).

    Each weather layer owns one and calls update() at the start of render(). No allocation.
    Pedal-held notes follow RenderSettings::pedal: held = like a pressed key, lines = half,
    off = ignored.
*/
class WeatherInput
{
public:
    static constexpr int numBins = 192;
    static constexpr int maxStrikesPerFrame = 32;

    struct Strike
    {
        int note;
        float velocity;   // 0–1
        float x;          // key centre, physical pixels
        Rgba colour;      // the note colour
    };

    void update (const FrameContext& frame);

    int getNumStrikes() const noexcept                       { return numStrikes; }
    const Strike& getStrike (int i) const noexcept           { return strikes[static_cast<size_t> (i)]; }

    /** 0–1, see WeatherActivity. */
    float getActivity() const noexcept                       { return activity.getLevel(); }

    /** 0–1 per note: 1 while the key sounds, easing off after it stops. */
    float getWarmth (int note) const noexcept                { return warmth[static_cast<size_t> (note & 127)]; }
    const std::array<float, 128>& getWarmthArray() const noexcept   { return warmth; }

    /** Light from the sounding notes at screen x: level 0–1 in `a`, colour in rgb. */
    Rgba getLightAt (float x) const noexcept;

    /** Top of the keyboard (the "ground"), physical pixels. */
    float getGround() const noexcept                         { return ground; }

private:
    WeatherActivity activity;
    std::array<std::uint32_t, 128> seenPressCount {};
    std::array<float, 128> warmth {};
    std::array<Strike, maxStrikesPerFrame> strikes {};
    int numStrikes = 0;
    bool primed = false;

    std::array<float, numBins> binLevel {};
    std::array<float, numBins> binR {}, binG {}, binB {};
    float viewWidth = 1.0f;
    float ground = 0.0f;
};

/** Small helpers shared by the weather layers. */
namespace weather
{
    /** Deterministic 0–1 noise from an integer (for fixed positions, e.g. stars). */
    inline float hash01 (std::uint32_t n) noexcept
    {
        n = (n ^ 61u) ^ (n >> 16);
        n *= 9u;
        n ^= n >> 4;
        n *= 0x27d4eb2du;
        n ^= n >> 15;
        return (float) (n & 0xffffffu) / (float) 0xffffffu;
    }

    inline Rgba scaled (Rgba c, float alpha) noexcept       { return c.withMultipliedAlpha (alpha); }

    inline Rgba mixRgb (Rgba a, Rgba b, float t) noexcept
    {
        return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a };
    }
} // namespace weather
} // namespace glitter::render
