#include "ElementParticles.h"

#include <cmath>

namespace glitter::render
{
float WindField::velocityAt (float /*x*/, float y, double time) const noexcept
{
    if (variation <= 0.0f || strength == 0.0f)
        return strength;

    const auto t = (float) std::fmod (time, 3600.0);
    const float band = std::sin (y / std::fmax (1.0f, bandHeight) * 2.1f + t * 0.9f);
    const float gust = std::sin (t * 0.37f) * std::sin (t * 0.23f + 1.0f);
    return strength * (1.0f + variation * (0.45f * band + 0.35f * gust));
}

bool ElementParticles::spawn (const ElementParticle& p) noexcept
{
    if (count >= capacity)
        return false;

    particles[static_cast<size_t> (count++)] = p;
    return true;
}

void ElementParticles::update (float dt, double time, float gravity, float drag, const WindField& wind) noexcept
{
    if (dt <= 0.0f)
        return;

    // dv/dt = -k (v - air) + g, solved exactly over dt for constant air and g:
    //   v(t) = vT + (v0 - vT) e,                 e = exp(-k t), vT = air + g / k
    //   x(t) = x0 + vT t + (v0 - vT) (1 - e) / k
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
        p.angle += p.spin * dt;

        if (hasDrag)
        {
            const float airX = p.windScale != 0.0f ? wind.velocityAt (p.x, p.y, time) * p.windScale : 0.0f;
            const float termX = airX;
            const float termY = g / drag;
            p.x += termX * dt + (p.vx - termX) * oneMinusEOverK;
            p.y += termY * dt + (p.vy - termY) * oneMinusEOverK;
            p.vx = termX + (p.vx - termX) * e;
            p.vy = termY + (p.vy - termY) * e;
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
