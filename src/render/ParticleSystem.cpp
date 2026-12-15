#include "ParticleSystem.h"

#include <cmath>

namespace glitter::render
{
bool ParticleSystem::spawn (const Particle& p) noexcept
{
    if (count >= capacity)
        return false;

    particles[static_cast<size_t> (count++)] = p;
    return true;
}

void ParticleSystem::update (float dt, float gravity, float drag) noexcept
{
    if (dt <= 0.0f)
        return;

    // Exact solution of dv/dt = -drag * v + gravity over dt:
    //   v(t) = v0 * e + g/k * (1 - e),                       e = exp(-k t)
    //   x(t) = x0 + (v0 - g/k) * (1 - e) / k + g/k * t
    // so splitting dt across frames gives the same path at any frame rate.
    const bool hasDrag = drag > 1.0e-6f;
    const float e = hasDrag ? std::exp (-drag * dt) : 1.0f;
    const float oneMinusEOverK = hasDrag ? (1.0f - e) / drag : dt;

    for (int i = count; --i >= 0;)
    {
        auto& p = particles[static_cast<size_t> (i)];
        p.age += dt;

        if (p.age >= p.life)
        {
            p = particles[static_cast<size_t> (--count)];   // swap-remove
            continue;
        }

        const float g = gravity * p.gravityScale;

        if (hasDrag)
        {
            const float terminal = g / drag;   // speed it settles at
            p.x += p.vx * oneMinusEOverK;
            p.y += (p.vy - terminal) * oneMinusEOverK + terminal * dt;
            p.vx *= e;
            p.vy = p.vy * e + terminal * (1.0f - e);
        }
        else
        {
            p.x += p.vx * dt;
            p.y += p.vy * dt + 0.5f * g * dt * dt;
            p.vy += g * dt;
        }
    }
}
} // namespace glitter::render
