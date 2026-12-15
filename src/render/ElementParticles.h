#pragma once

#include <array>
#include <cstdint>

namespace glitter::render
{
/** Moving air for the element sparks (V-003): a horizontal wind whose speed varies with
    height (bands) and over time (gusts). Pure function of position and time, so it is the
    same at any frame rate. Logic only, unit-tested. */
struct WindField
{
    float strength = 0.0f;    // mean wind speed, px/s; negative blows to the left
    float variation = 0.0f;   // 0 = steady and uniform, 1 = strong bands and gusts
    float bandHeight = 120.0f;// px between fast and slow bands

    /** Horizontal air speed at (x, y) at `time` seconds. */
    float velocityAt (float x, float y, double time) const noexcept;
};

/** One element spark. Positions in physical pixels, y down; velocities in pixels/s. */
struct ElementParticle
{
    float x = 0.0f, y = 0.0f;
    float vx = 0.0f, vy = 0.0f;
    float age = 0.0f, life = 1.0f;   // seconds
    float size = 2.0f;               // pixels
    float r = 1.0f, g = 1.0f, b = 1.0f;
    float brightness = 1.0f;         // 0–1
    float heat = 0.0f;               // 0–1: how white-hot it starts
    float gravityScale = 1.0f;       // 1 = falls, negative = floats up
    float windScale = 1.0f;          // how much the wind carries it
    float angle = 0.0f, spin = 0.0f; // radians, radians/s
    float phase = 0.0f;              // free per-particle phase (flicker, wobble)
    std::uint8_t kind = 0;           // sprite: see ElementSparkLayer
};

/** Fixed-size pool of element sparks with gravity, air drag and wind.

    The drag pulls each particle's velocity towards the local air velocity (wind in x, still
    air in y); with gravity that is solved exactly over each step, so for steady, uniform
    wind the path doesn't depend on how time is split into frames. spawn() never allocates;
    when the pool is full the new particle is dropped. Logic only, unit-tested.
*/
class ElementParticles
{
public:
    static constexpr int capacity = 6144;

    bool spawn (const ElementParticle& p) noexcept;

    /** Advances everything by `dt` seconds (`time` = the clock at the end of the step, for the
        wind), removes particles past their life. `gravity` px/s² (down), `drag` 1/s. */
    void update (float dt, double time, float gravity, float drag, const WindField& wind) noexcept;

    void clear() noexcept { count = 0; }

    int size() const noexcept                                    { return count; }
    const ElementParticle& operator[] (int index) const noexcept { return particles[static_cast<size_t> (index)]; }
    const ElementParticle* begin() const noexcept                { return particles.data(); }
    const ElementParticle* end() const noexcept                  { return particles.data() + count; }

private:
    std::array<ElementParticle, capacity> particles {};
    int count = 0;
};
} // namespace glitter::render
