#pragma once

#include <array>

namespace glitter::render
{
/** One spark. Positions in physical pixels, y down; velocities in pixels per second. */
struct Particle
{
    float x = 0.0f, y = 0.0f;
    float vx = 0.0f, vy = 0.0f;
    float age = 0.0f, life = 1.0f;   // seconds
    float size = 2.0f;               // pixels
    float r = 1.0f, g = 1.0f, b = 1.0f;
    float brightness = 1.0f;         // 0–1
    float heat = 0.0f;               // 0–1: how white-hot it starts
    float gravityScale = 1.0f;       // 1 = falls normally, negative = floats up
};

/** Fixed-size pool of particles with gravity and air drag.

    Logic only (no GL), unit-tested. spawn() never allocates: when the pool is full the new
    particle is dropped. update() integrates motion exactly for constant gravity + linear
    drag, so the result does not depend on how the time is split into frames.
*/
class ParticleSystem
{
public:
    static constexpr int capacity = 8192;

    /** Adds a particle; returns false (and drops it) if the pool is full. */
    bool spawn (const Particle& p) noexcept;

    /** Advances every particle by `dt` seconds and removes the ones past their life.
        `gravity` in pixels/s² (positive = down), `drag` in 1/s. */
    void update (float dt, float gravity, float drag) noexcept;

    void clear() noexcept { count = 0; }

    int size() const noexcept                               { return count; }
    const Particle& operator[] (int index) const noexcept   { return particles[static_cast<size_t> (index)]; }
    const Particle* begin() const noexcept                  { return particles.data(); }
    const Particle* end() const noexcept                    { return particles.data() + count; }

private:
    std::array<Particle, capacity> particles {};
    int count = 0;
};
} // namespace glitter::render
