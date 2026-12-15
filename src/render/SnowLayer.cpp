#include "SnowLayer.h"

#include "LayerRegistry.h"

#include <cmath>

namespace glitter::render
{
namespace
{
const LayerRegistration registration { LayerType::of<SnowLayer> ("snow", "Snow") };

constexpr float baseFallSpeed = 55.0f;       // logical px/s, nearest flakes
constexpr float baseFlakesPerSecond = 40.0f; // density 1, 1600 px wide
} // namespace

SnowLayer::SnowLayer() = default;

ParamSpecs SnowLayer::getParamSpecs()
{
    return { ParamSpec::number ("density", "Snow amount", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("react", "More snow with playing", 0.5f, 0.0f, 2.0f),
             ParamSpec::number ("size", "Flake size", 1.0f, 0.3f, 3.0f),
             ParamSpec::number ("speed", "Fall speed", 1.0f, 0.2f, 3.0f),
             ParamSpec::number ("wind", "Wind", 0.2f, -2.0f, 2.0f),
             ParamSpec::number ("sway", "Sway", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("gust", "Gusts from strikes", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("glow", "Notes light the flakes", 1.0f, 0.0f, 2.0f),
             ParamSpec::colour ("colour", "Flake colour", { 0.92f, 0.96f, 1.0f, 0.85f }) };
}

void SnowLayer::applyParams (const LayerParams& p)
{
    density = p.getNumber ("density", 1.0f);
    react = p.getNumber ("react", 0.5f);
    size = p.getNumber ("size", 1.0f);
    speed = p.getNumber ("speed", 1.0f);
    wind = p.getNumber ("wind", 0.2f);
    sway = p.getNumber ("sway", 1.0f);
    gust = p.getNumber ("gust", 1.0f);
    glow = p.getNumber ("glow", 1.0f);
    colour = p.getColour ("colour");
}

void SnowLayer::contextCreated (juce::OpenGLContext& context)   { sprites.create (context); }
void SnowLayer::contextClosing()                                 { sprites.release(); }

void SnowLayer::spawn (const FrameContext& frame, bool anywhere)
{
    if (numFlakes >= maxFlakes)
        return;

    const float w = frame.view.getWidth();
    const float ground = input.getGround();
    auto& f = flakes[static_cast<size_t> (numFlakes++)];
    f.depth = std::pow (random.nextFloat(), 1.3f);   // 0 far – 1 near
    f.x = rand (-0.1f * w, 1.1f * w);
    f.y = anywhere ? rand (-0.05f * ground, ground) : rand (-0.08f * ground, -0.01f * ground);
    f.vx = 0.0f;
    f.vy = 0.0f;
    f.phase = rand (0.0f, juce::MathConstants<float>::twoPi);
    f.size = (1.0f + 3.2f * f.depth * f.depth) * rand (0.7f, 1.3f) * frame.scale * size;
    f.spin = rand (0.5f, 1.6f);
}

void SnowLayer::render (const FrameContext& frame)
{
    input.update (frame);

    const auto dt = (float) frame.deltaTime;
    const auto t = (float) std::fmod (frame.time, 100000.0);
    const float s = frame.scale;
    const float w = frame.view.getWidth(), h = frame.view.getHeight();
    const float ground = input.getGround();

    if (ground <= 1.0f)
        return;

    const float intensity = juce::jlimit (0.0f, 2.0f, input.getActivity() * react);
    const float perSecond = baseFlakesPerSecond * density * (1.0f + 1.5f * intensity) * (w / (1600.0f * s));
    const float avgFall = baseFallSpeed * s * speed * 0.6f;
    const int expected = juce::jmin (maxFlakes, (int) (perSecond * ground / avgFall));

    if (numFlakes < expected / 3)
        while (numFlakes < expected * 2 / 3)
            spawn (frame, true);

    spawnDebt += perSecond * dt;

    while (spawnDebt >= 1.0f)
    {
        spawnDebt -= 1.0f;
        spawn (frame, false);
    }

    // Gusts: each strike blows the flakes above the key up and outwards.
    for (int i = 0; i < input.getNumStrikes() && gust > 0.0f; ++i)
    {
        const auto& st = input.getStrike (i);
        const float reach = (90.0f + 160.0f * st.velocity) * s;
        const float push = (120.0f + 380.0f * st.velocity) * s * gust;

        for (int k = 0; k < numFlakes; ++k)
        {
            auto& f = flakes[static_cast<size_t> (k)];
            const float dx = f.x - st.x;
            const float dy = (ground - f.y) * 0.5f;    // reaches higher than wide

            if (std::abs (dx) > reach || dy > reach)
                continue;

            const float d = std::sqrt (dx * dx + dy * dy) / reach;

            if (d >= 1.0f)
                continue;

            const float k2 = (1.0f - d) * (1.0f - d) * (0.4f + 0.6f * f.depth);
            f.vx += (dx >= 0.0f ? 1.0f : -1.0f) * push * 0.6f * k2;
            f.vy -= push * k2;
        }
    }

    const float drag = std::exp (-dt * 1.6f);
    const float windSpeed = wind * 40.0f * s;

    for (int i = 0; i < numFlakes;)
    {
        auto& f = flakes[static_cast<size_t> (i)];
        const float fall = baseFallSpeed * s * speed * (0.35f + 0.65f * f.depth);
        const float swayV = std::sin (t * 0.9f * f.spin + f.phase) * 22.0f * s * sway * (0.4f + 0.6f * f.depth);

        f.vx *= drag;
        f.vy *= drag;
        f.x += (windSpeed * (0.5f + 0.5f * f.depth) + swayV + f.vx) * dt;
        f.y += (fall + f.vy) * dt;

        if (f.y >= ground + f.size || f.x < -0.15f * w || f.x > 1.15f * w || f.y < -0.5f * ground)
        {
            flakes[static_cast<size_t> (i)] = flakes[static_cast<size_t> (--numFlakes)];
            continue;
        }

        const auto light = input.getLightAt (f.x);
        const float nearGround = juce::jlimit (0.0f, 1.0f, f.y / ground);
        const float lit = juce::jmin (1.0f, light.a * glow * (0.25f + 0.75f * nearGround * nearGround));
        auto c = weather::mixRgb (colour, light, lit * 0.8f);
        c.a = colour.a * (0.45f + 0.55f * f.depth) * (1.0f + 1.5f * lit);

        // Twinkle as the flake turns.
        const float turn = 0.75f + 0.25f * std::sin (t * 3.0f * f.spin + f.phase * 3.0f);
        sprites.addSpot (f.x, f.y, 2.0f * f.size * turn, 2.0f * f.size, c, 0.35f + 0.5f * f.depth);
        ++i;
    }

    sprites.flush (w, h, true);
}
} // namespace glitter::render
