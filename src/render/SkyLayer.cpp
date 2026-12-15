#include "SkyLayer.h"

#include "LayerRegistry.h"
#include "QuadBatch.h"

#include <cmath>

namespace glitter::render
{
namespace
{
const LayerRegistration registration { LayerType::of<SkyLayer> ("sky", "Weather sky") };

Rgba brighten (Rgba c, float amount)
{
    return { juce::jmin (1.0f, c.r * amount), juce::jmin (1.0f, c.g * amount), juce::jmin (1.0f, c.b * amount), c.a };
}
} // namespace

SkyLayer::SkyLayer() = default;

ParamSpecs SkyLayer::getParamSpecs()
{
    return { ParamSpec::colour ("top", "Sky top", { 0.03f, 0.04f, 0.09f, 1.0f }),
             ParamSpec::colour ("horizon", "Horizon", { 0.10f, 0.12f, 0.20f, 1.0f }),
             ParamSpec::colour ("topLit", "Sky top (playing)", { 0.08f, 0.12f, 0.25f, 1.0f }),
             ParamSpec::colour ("horizonLit", "Horizon (playing)", { 0.30f, 0.30f, 0.42f, 1.0f }),
             ParamSpec::number ("react", "Reacts to playing", 1.0f, 0.0f, 2.0f),
             ParamSpec::number ("stars", "Stars", 0.0f, 0.0f, 2.0f),
             ParamSpec::toggle ("sun", "Sun", false),
             ParamSpec::colour ("sunColour", "Sun colour", { 1.0f, 0.78f, 0.45f, 1.0f }),
             ParamSpec::number ("sunX", "Sun position", 0.5f, 0.0f, 1.0f),
             ParamSpec::number ("sunHeight", "Sun height", 0.15f, 0.0f, 1.0f),
             ParamSpec::number ("sunRise", "Sun rises with playing", 0.3f, 0.0f, 1.0f),
             ParamSpec::number ("sunSize", "Sun size", 1.0f, 0.2f, 3.0f),
             ParamSpec::number ("rays", "Sun rays", 1.0f, 0.0f, 2.0f) };
}

void SkyLayer::applyParams (const LayerParams& p)
{
    top = p.getColour ("top");
    horizon = p.getColour ("horizon");
    topLit = p.getColour ("topLit");
    horizonLit = p.getColour ("horizonLit");
    react = p.getNumber ("react", 1.0f);
    stars = p.getNumber ("stars");
    sun = p.getToggle ("sun");
    sunColour = p.getColour ("sunColour");
    sunX = p.getNumber ("sunX", 0.5f);
    sunHeight = p.getNumber ("sunHeight", 0.15f);
    sunRise = p.getNumber ("sunRise", 0.3f);
    sunSize = p.getNumber ("sunSize", 1.0f);
    rays = p.getNumber ("rays", 1.0f);
}

void SkyLayer::contextCreated (juce::OpenGLContext& context)   { sprites.create (context); }
void SkyLayer::contextClosing()                                 { sprites.release(); }

void SkyLayer::render (const FrameContext& frame)
{
    input.update (frame);

    const auto dt = (float) frame.deltaTime;
    const auto t = (float) std::fmod (frame.time, 100000.0);
    const auto view = frame.view;
    const float ground = juce::jmax (view.getHeight() * 0.3f, input.getGround());
    const float s = frame.scale;

    // Slow, calm response for the sky itself; strikes give a short pulse on top.
    smoothActivity += (input.getActivity() - smoothActivity) * (1.0f - std::exp (-dt / 0.8f));

    for (int i = 0; i < input.getNumStrikes(); ++i)
        pulse = juce::jmin (1.5f, pulse + 0.25f + 0.5f * input.getStrike (i).velocity);

    pulse *= std::exp (-dt / 0.45f);

    const float lit = juce::jlimit (0.0f, 1.0f, smoothActivity * react);
    const auto skyTop = top.interpolatedWith (topLit, lit);
    const auto skyHorizon = horizon.interpolatedWith (horizonLit, lit);
    const auto skyMid = skyTop.interpolatedWith (skyHorizon, 0.35f);

    // Gradient: top -> mid (60 %) -> horizon at the keyboard, horizon colour below it.
    const float midY = ground * 0.6f;
    frame.quads.addVerticalGradient ({ 0.0f, 0.0f, view.getWidth(), midY }, skyTop, skyMid);
    frame.quads.addVerticalGradient ({ 0.0f, midY, view.getWidth(), ground - midY }, skyMid, skyHorizon);
    frame.quads.addRect ({ 0.0f, ground, view.getWidth(), view.getHeight() - ground }, skyHorizon);
    frame.quads.flush();

    // Stars: fixed positions, each twinkling at its own pace; washed out as the sky lights up.
    if (stars > 0.0f)
    {
        const int count = juce::jmin (numStars, (int) ((float) numStars * 0.5f * stars));
        const float fade = 1.0f - 0.85f * lit;

        for (int i = 0; i < count; ++i)
        {
            const auto u = static_cast<std::uint32_t> (i) * 7u;
            const float x = weather::hash01 (u + 1) * view.getWidth();
            const float y = std::pow (weather::hash01 (u + 2), 1.4f) * ground * 0.92f;
            const float size = (0.6f + 1.6f * std::pow (weather::hash01 (u + 3), 3.0f)) * s;
            const float speed = 0.5f + 2.5f * weather::hash01 (u + 4);
            const float twinkle = 0.55f + 0.45f * std::sin (t * speed + 40.0f * weather::hash01 (u + 5));
            const float height = 1.0f - y / ground;   // dimmer near the horizon haze
            const float a = (0.25f + 0.75f * weather::hash01 (u + 6)) * twinkle * fade * (0.3f + 0.7f * height);
            const Rgba c { 0.85f + 0.15f * weather::hash01 (u + 3), 0.9f, 1.0f, a };
            sprites.addSpot (x, y, size * 2.2f, size * 2.2f, c, 0.6f);
        }
    }

    // Sun: halo, disc and rays. Climbs with the playing.
    if (sun)
    {
        const float skyH = ground;
        const float height = juce::jlimit (0.0f, 1.0f, sunHeight + sunRise * lit);
        const float cx = sunX * view.getWidth();
        const float cy = ground - height * skyH * 0.85f;
        const float radius = juce::jmin (view.getWidth(), skyH) * 0.045f * sunSize;
        const float energy = 0.75f + 0.25f * lit + 0.25f * pulse;

        sprites.addSpot (cx, cy, radius * 14.0f, radius * 10.0f, sunColour.withAlpha (0.20f * energy));
        sprites.addSpot (cx, cy, radius * 6.0f, radius * 6.0f, sunColour.withAlpha (0.35f * energy));
        sprites.addSpot (cx, cy, radius * 2.0f, radius * 2.0f, brighten (sunColour, 1.2f).withAlpha (0.9f), 1.0f);

        if (rays > 0.0f)
        {
            for (int i = 0; i < numRays; ++i)
            {
                const auto u = static_cast<std::uint32_t> (i) * 13u + 1000u;
                const float base = (float) i / (float) numRays * juce::MathConstants<float>::twoPi;
                const float angle = base + 0.05f * t * (weather::hash01 (u) < 0.5f ? 1.0f : -0.7f)
                                    + 0.3f * weather::hash01 (u + 1);
                const float len = skyH * (0.6f + 0.7f * weather::hash01 (u + 2)) * (0.8f + 0.3f * lit + 0.2f * pulse);
                const float breathe = 0.5f + 0.5f * std::sin (t * (0.3f + 0.5f * weather::hash01 (u + 3)) + 6.0f * weather::hash01 (u + 4));
                const float a = rays * (0.04f + 0.07f * breathe) * energy;
                const float w = radius * (0.8f + 1.6f * weather::hash01 (u + 5)) * (1.0f + 0.5f * pulse);
                const float dx = std::cos (angle), dy = std::sin (angle);
                sprites.addStreak (cx + dx * radius, cy + dy * radius, cx + dx * len, cy + dy * len, w, sunColour.withAlpha (a));
            }
        }
    }

    sprites.flush (view.getWidth(), view.getHeight(), true);
}
} // namespace glitter::render
