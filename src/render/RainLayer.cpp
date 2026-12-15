#include "RainLayer.h"

#include "LayerRegistry.h"

#include <cmath>

namespace glitter::render
{
namespace
{
const LayerRegistration registration { LayerType::of<RainLayer> ("rain", "Rain") };

constexpr float baseFallSpeed = 900.0f;     // logical px/s
constexpr float baseDropsPerSecond = 90.0f; // at density 1, nobody playing
constexpr float splashGravity = 1400.0f;    // logical px/s²
} // namespace

RainLayer::RainLayer() = default;

ParamSpecs RainLayer::getParamSpecs()
{
    return { ParamSpec::number ("density", "Rain amount", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("react", "Heavier with playing", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("speed", "Fall speed", 1.0f, 0.3f, 3.0f),
             ParamSpec::number ("wind", "Wind", 0.3f, -2.0f, 2.0f),
             ParamSpec::number ("length", "Streak length", 1.0f, 0.2f, 3.0f),
             ParamSpec::colour ("colour", "Drop colour", { 0.70f, 0.82f, 1.0f, 0.45f }),
             ParamSpec::number ("tint", "Notes colour the rain", 0.6f, 0.0f, 1.0f),
             ParamSpec::toggle ("splashes", "Splashes", true),
             ParamSpec::toggle ("ripples", "Ripples on strikes", true) };
}

void RainLayer::applyParams (const LayerParams& p)
{
    density = p.getNumber ("density", 1.0f);
    react = p.getNumber ("react", 1.0f);
    speed = p.getNumber ("speed", 1.0f);
    wind = p.getNumber ("wind", 0.3f);
    length = p.getNumber ("length", 1.0f);
    colour = p.getColour ("colour");
    tint = p.getNumber ("tint", 0.6f);
    splashes = p.getToggle ("splashes", true);
    ripples = p.getToggle ("ripples", true);
}

void RainLayer::contextCreated (juce::OpenGLContext& context)   { sprites.create (context); }
void RainLayer::contextClosing()                                 { sprites.release(); }

void RainLayer::spawnDrop (const FrameContext& frame, float intensity, bool anywhere)
{
    if (numDrops >= maxDrops)
        return;

    const float ground = input.getGround();
    const float w = frame.view.getWidth();
    auto& d = drops[static_cast<size_t> (numDrops++)];
    d.depth = std::pow (random.nextFloat(), 1.5f);     // 0 far (thin, slow, dim) – 1 near
    d.y = anywhere ? rand (-0.1f * ground, ground) : rand (-0.15f * ground, -0.02f * ground);
    // Wind carries drops sideways: start them upwind so they land across the whole width.
    d.x = rand (-0.05f * w, 1.05f * w) - wind * 0.35f * (ground - d.y);
    d.speed = baseFallSpeed * frame.scale * speed * (0.55f + 0.6f * d.depth) * (1.0f + 0.35f * intensity) * rand (0.9f, 1.1f);
    d.length = (14.0f + 30.0f * d.depth) * frame.scale * length * (1.0f + 0.6f * intensity);
    d.alpha = (0.25f + 0.75f * d.depth) * rand (0.6f, 1.0f);
}

void RainLayer::addSplash (float x, float y, float vx, float vy, float size, Rgba c, float life)
{
    if (numSplashes < maxSplashes)
        splashPool[static_cast<size_t> (numSplashes++)] = { x, y, vx, vy, 0.0f, life, size, c };
}

void RainLayer::addRipple (float x, float y, float size, Rgba c, float life)
{
    if (numRipples < maxRipples)
        ripplePool[static_cast<size_t> (numRipples++)] = { x, y, 0.0f, life, size, c };
}

void RainLayer::render (const FrameContext& frame)
{
    input.update (frame);

    const auto dt = (float) frame.deltaTime;
    const float s = frame.scale;
    const float w = frame.view.getWidth(), h = frame.view.getHeight();
    const float ground = input.getGround();

    if (ground <= 1.0f)
        return;

    const float intensity = juce::jlimit (0.0f, 2.0f, input.getActivity() * react);
    const float windX = wind * 0.35f;   // horizontal speed per unit of fall speed

    // Fill the sky at once the first time (or after a big density jump) instead of waiting.
    const float perSecond = baseDropsPerSecond * density * (1.0f + 5.0f * intensity) * (w / (1600.0f * s));
    const int expected = juce::jmin (maxDrops, (int) (perSecond * ground / (baseFallSpeed * s * speed * 0.9f)));

    if (numDrops < expected / 3)
        while (numDrops < expected / 2)
            spawnDrop (frame, intensity, true);

    spawnDebt += perSecond * dt;

    while (spawnDebt >= 1.0f)
    {
        spawnDebt -= 1.0f;
        spawnDrop (frame, intensity, false);
    }

    // Strikes: a crown of splashes in the note colour, and a ripple.
    for (int i = 0; i < input.getNumStrikes(); ++i)
    {
        const auto& st = input.getStrike (i);
        const auto c = st.colour.interpolatedWith ({ 1.0f, 1.0f, 1.0f, 1.0f }, 0.3f);

        if (splashes)
        {
            const int n = 6 + (int) (18.0f * st.velocity);

            for (int k = 0; k < n; ++k)
            {
                const float a = rand (-1.1f, 1.1f);
                const float v = rand (150.0f, 380.0f + 300.0f * st.velocity) * s;
                addSplash (st.x + rand (-4.0f, 4.0f) * s, ground, std::sin (a) * v, -std::cos (a) * v,
                           rand (1.2f, 2.4f) * s, c.withAlpha (0.8f), rand (0.35f, 0.7f));
            }
        }

        if (ripples)
        {
            addRipple (st.x, ground, (40.0f + 90.0f * st.velocity) * s, c.withAlpha (0.55f + 0.4f * st.velocity), 0.9f + 0.6f * st.velocity);
            addRipple (st.x, ground, (20.0f + 45.0f * st.velocity) * s, c.withAlpha (0.4f), 0.6f);
        }
    }

    // Drops: fall, and splash on the keyboard line.
    for (int i = 0; i < numDrops;)
    {
        auto& d = drops[static_cast<size_t> (i)];
        d.y += d.speed * dt;
        d.x += d.speed * windX * dt;

        if (d.y >= ground)
        {
            if (splashes && d.depth > 0.45f && random.nextFloat() < 0.55f)
            {
                const auto light = input.getLightAt (d.x);
                auto c = weather::mixRgb (colour, light, light.a * tint).withAlpha (0.55f * d.alpha + 0.4f * light.a);
                const int n = 1 + (int) (random.nextFloat() * 2.5f);

                for (int k = 0; k < n; ++k)
                    addSplash (d.x, ground, rand (-90.0f, 90.0f) * s + windX * 60.0f * s, -rand (60.0f, 170.0f) * s * (0.6f + d.depth),
                               rand (0.8f, 1.5f) * s, c, rand (0.18f, 0.32f));

                if (ripples && random.nextFloat() < 0.12f)
                    addRipple (d.x, ground, rand (8.0f, 18.0f) * s, c.withAlpha (0.25f), 0.45f);
            }

            drops[static_cast<size_t> (i)] = drops[static_cast<size_t> (--numDrops)];
            continue;
        }

        if (d.x < -0.5f * w || d.x > 1.5f * w)
        {
            drops[static_cast<size_t> (i)] = drops[static_cast<size_t> (--numDrops)];
            continue;
        }

        // Near the keys, the drop catches the light of the notes below it.
        const auto light = input.getLightAt (d.x);
        const float nearGround = juce::jlimit (0.0f, 1.0f, d.y / ground);
        const float lightAmount = light.a * tint * (0.35f + 0.65f * nearGround);
        auto c = weather::mixRgb (colour, light, juce::jmin (1.0f, lightAmount * 1.4f));
        c.a = colour.a * d.alpha * (1.0f + 1.2f * lightAmount);

        const float dx = windX, dy = 1.0f;
        const float norm = 1.0f / std::sqrt (dx * dx + dy * dy);
        const float halfW = (0.6f + 0.9f * d.depth) * s;
        sprites.addStreak (d.x - dx * norm * d.length, d.y - dy * norm * d.length, d.x, d.y, halfW, c, 0.2f * d.depth);
        ++i;
    }

    // Splashes: little droplets thrown up, falling back.
    const float g = splashGravity * s;

    for (int i = 0; i < numSplashes;)
    {
        auto& p = splashPool[static_cast<size_t> (i)];
        p.age += dt;
        p.vy += g * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;

        if (p.age >= p.life || p.y > ground + 2.0f * s)
        {
            splashPool[static_cast<size_t> (i)] = splashPool[static_cast<size_t> (--numSplashes)];
            continue;
        }

        const float fade = 1.0f - p.age / p.life;
        const float sp = std::sqrt (p.vx * p.vx + p.vy * p.vy);
        const float tail = juce::jmin (6.0f * s, sp * 0.012f);
        const float nx = sp > 0.0f ? p.vx / sp : 0.0f, ny = sp > 0.0f ? p.vy / sp : -1.0f;
        sprites.addStreak (p.x - nx * tail, p.y - ny * tail, p.x, p.y, p.size, p.colour.withMultipliedAlpha (fade), 0.3f);
        ++i;
    }

    // Ripples: flat rings spreading along the keyboard line.
    for (int i = 0; i < numRipples;)
    {
        auto& r = ripplePool[static_cast<size_t> (i)];
        r.age += dt;

        if (r.age >= r.life)
        {
            ripplePool[static_cast<size_t> (i)] = ripplePool[static_cast<size_t> (--numRipples)];
            continue;
        }

        const float k = r.age / r.life;
        const float grow = 1.0f - (1.0f - k) * (1.0f - k);
        const float rx = r.size * (0.2f + 1.3f * grow);
        sprites.addRing (r.x, r.y, rx, rx * 0.22f, 0.25f, r.colour.withMultipliedAlpha ((1.0f - k) * (1.0f - k)));
        ++i;
    }

    sprites.flush (w, h, true);
}
} // namespace glitter::render
