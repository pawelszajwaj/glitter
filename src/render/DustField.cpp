#include "DustField.h"

#include <algorithm>
#include <cmath>

namespace glitter::render
{
namespace
{
constexpr float twoPi = 6.2831853f;
constexpr float pushDrag = 2.5f;          // 1/s: how fast the birth push dies away
constexpr float riseEaseSeconds = 1.2f;   // time to reach full rise speed
constexpr float fadeInSeconds = 0.35f;
} // namespace

bool DustField::spawn (const DustMote& m) noexcept
{
    if (count >= capacity)
        return false;

    motes[static_cast<size_t> (count++)] = m;
    return true;
}

float DustField::fastSin (float x) noexcept
{
    // Reduce to [-pi, pi], then a parabola with one refinement step.
    constexpr float invTwoPi = 1.0f / twoPi;
    x -= twoPi * std::floor (x * invTwoPi + 0.5f);
    constexpr float b = 4.0f / 3.14159265f, c = -4.0f / (3.14159265f * 3.14159265f);
    const float y = b * x + c * x * std::abs (x);
    return 0.225f * (y * std::abs (y) - y) + y;
}

float DustField::getCrowding() const noexcept
{
    const float full = (float) count / (float) capacity;
    return std::clamp ((full - 0.6f) / 0.4f, 0.0f, 1.0f);
}

float DustField::riseEaseAt (float age) noexcept
{
    const float k = std::clamp (age / riseEaseSeconds, 0.0f, 1.0f);
    return k * k * (3.0f - 2.0f * k);   // smoothstep
}

float DustField::fadeAt (float age, float life) noexcept
{
    if (life <= 0.0f || age >= life)
        return 0.0f;

    const float in = std::clamp (age / fadeInSeconds, 0.0f, 1.0f);
    const float k = std::clamp (age / life, 0.0f, 1.0f);
    const float out = 1.0f - k * k;      // lingers, then fades with an ease-out
    return in * in * (3.0f - 2.0f * in) * out * out;
}

void DustField::update (float dt, double time, const Motion& motion, float top) noexcept
{
    if (dt <= 0.0f)
        return;

    const float t = (float) std::fmod (time, 10000.0);
    const float s = motion.scale;
    const float decay = std::exp (-pushDrag * dt);

    // Swirl: velocity from a stream function psi = A sin(kx x + w1 t + p) cos(ky y - w2 t),
    // so the flow has no sources or sinks (dust curls, it doesn't bunch up or spread out).
    const float kx = twoPi / (260.0f * s);
    const float ky = twoPi / (190.0f * s);
    const float curlSpeed = 14.0f * s * motion.curl;
    const float swaySpeed = 16.0f * s * motion.sway;
    const float waveK = 0.012f / s;

    for (int i = 0; i < count;)
    {
        auto& m = motes[static_cast<size_t> (i)];
        m.age += dt * motion.ageRate;

        if (m.age >= m.life || m.y < top)
        {
            m = motes[static_cast<size_t> (--count)];
            continue;
        }

        const float p = m.phase * twoPi;
        const float a = kx * m.x + 0.23f * t + p;
        const float b = ky * m.y - 0.17f * t;
        // u = d psi / dy, v = -d psi / dx (normalised so curlSpeed is the peak speed)
        const float u = -fastSin (a) * fastSin (b);
        const float v = -fastCos (a) * fastCos (b);
        const float wave = fastSin (0.9f * t + p * 1.7f + m.y * waveK);

        const float ease = riseEaseAt (m.age);
        const float driftX = m.freedom * ease * (u * curlSpeed + wave * swaySpeed);
        const float driftY = m.freedom * ease * v * curlSpeed * 0.6f - motion.rise * ease;

        m.x += (m.vx + driftX) * dt;
        m.y += (m.vy + driftY) * dt;
        m.vx *= decay;
        m.vy *= decay;
        ++i;
    }
}
} // namespace glitter::render
