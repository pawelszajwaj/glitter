#pragma once

namespace glitter::render
{
/** How hard the piano is being played right now, as one smoothed 0–1 level (V-004).

    Weather layers use it to scale themselves with the playing: heavier rain, brighter sky.
    Strikes add energy (velocity), which decays over a couple of seconds; sounding notes keep
    a floor. The level eases towards its target quickly when the playing gets harder and
    slowly when it stops, so the weather calms down gently.

    Logic only (no GL), unit-tested. Exact exponential decay per update, so the result
    barely depends on how time is split into frames.
*/
class WeatherActivity
{
public:
    /** A key was struck, velocity 0–1. */
    void strike (float velocity) noexcept;

    /** Advances by `dt` seconds; `numSounding` = keys down or held by the pedal. */
    void update (float dt, int numSounding) noexcept;

    /** 0 = nobody plays, 1 = playing hard. */
    float getLevel() const noexcept     { return level; }

    void reset() noexcept               { energy = 0.0f; level = 0.0f; }

    static constexpr float energyHalfLife = 1.2f;     // seconds
    static constexpr float riseTime = 0.35f;          // seconds (time constant)
    static constexpr float fallTime = 2.5f;           // seconds (time constant)

private:
    float energy = 0.0f;
    float level = 0.0f;
};
} // namespace glitter::render
