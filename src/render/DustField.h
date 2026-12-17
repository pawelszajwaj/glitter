#pragma once

#include <array>

namespace glitter::render
{
/** One grain of dust (V-011). Positions in physical pixels, y down. */
struct DustMote
{
    float x = 0.0f, y = 0.0f;
    float vx = 0.0f, vy = 0.0f;   // the small push it was born with (decays); pixels/s
    float age = 0.0f, life = 3.0f;   // seconds
    float size = 2.0f;               // diameter, pixels
    float phase = 0.0f;              // 0–1, de-synchronises swirl and sway (grains of one wisp
                                     // share it, so they swirl together); the layer's twinkle
                                     // uses its own sparkPhase
    float r = 1.0f, g = 1.0f, b = 1.0f;
    float brightness = 1.0f;         // 0–1
    float freedom = 1.0f;            // 0–1: how much curl / sway move it (columns stay put)

    // V-019 wisps: the rise follows a heading (radians from straight up, + = right) that bends
    // at `bend` rad/s for the first few seconds; `speed` scales the rise. Grains of one strike
    // share heading and bend, so with a little speed spread they string out into a curved wisp.
    // Defaults (0, 0, 1) rise straight up, as before.
    float heading = 0.0f, bend = 0.0f, speed = 1.0f;

    // V-019 trails: two points chase the grain (each lags `trail` seconds behind the one in
    // front), so a moving grain draws a short, slightly curved tail of length <= 2 x speed x trail.
    // 0 = no tail. spawn() puts both points on the grain.
    float trail = 0.0f;
    float tail1x = 0.0f, tail1y = 0.0f, tail2x = 0.0f, tail2y = 0.0f;
    float glint = 0.0f;              // 0–1: a bright sparkle grain (drawn with a white-hot core)
    float sparkPhase = 0.0f;         // 0–1, de-synchronises twinkle (the layer sets it)
};

/** Fixed-size pool of slowly drifting dust (V-011), logic only (no GL), unit-tested.

    Motion: every mote starts almost still and eases into a gentle upward drift (`rise`) over
    its first second, while a slow divergence-free swirl (`curl`) and a side-to-side wave
    (`sway`) carry it sideways. The push a mote is born with decays quickly, so nothing ever
    shoots or bursts. spawn() never allocates: when the pool is full the new mote is dropped.
*/
class DustField
{
public:
    static constexpr int capacity = 4096;

    struct Motion
    {
        float rise = 50.0f;        // pixels/s, upward
        float curl = 1.0f;         // 0–3, swirl strength
        float sway = 0.5f;         // 0–3, side-to-side wave strength
        float scale = 1.0f;        // physical pixels per logical pixel (sizes the swirl)
        float ageRate = 1.0f;      // < 1 makes motes last longer (pedal down)
    };

    /** Adds a mote; returns false (and drops it) if the pool is full. */
    bool spawn (const DustMote& m) noexcept;

    /** Advances every mote by `dt` seconds at time `time`, removes the dead ones and those
        that left the top of the view (y < `top`). */
    void update (float dt, double time, const Motion& motion, float top) noexcept;

    void clear() noexcept { count = 0; }

    int size() const noexcept                              { return count; }
    const DustMote& operator[] (int index) const noexcept  { return motes[static_cast<size_t> (index)]; }
    const DustMote* begin() const noexcept                 { return motes.data(); }
    const DustMote* end() const noexcept                   { return motes.data() + count; }

    /** How visible a mote is at age/life `k` 0–1: eases in, lingers, fades out softly. */
    static float fadeAt (float age, float life) noexcept;

    /** Upward speed factor 0–1 at `age`: starts at 0 (almost still), eases to 1. */
    static float riseEaseAt (float age) noexcept;

    /** V-019: the rise direction (radians from straight up) of a wisp grain at `age`: the
        heading bends for the first `bendSeconds`, then holds; never past ±`maxHeading`. */
    static float headingAt (float heading, float bend, float age) noexcept;
    static constexpr float bendSeconds = 2.5f, maxHeading = 1.25f;

    /** 0 while the pool is under 60 % full, rising to 1 when it is full: spawners multiply
        their rate by (1 - crowding), so a busy passage thins the dust out instead of
        hitting the limit and stopping. */
    float getCrowding() const noexcept;

    /** Cheap sine (max error ~0.001), good enough for motion and twinkle; any x. */
    static float fastSin (float x) noexcept;
    static float fastCos (float x) noexcept   { return fastSin (x + 1.5707963f); }

private:
    std::array<DustMote, capacity> motes {};
    int count = 0;
};
} // namespace glitter::render
