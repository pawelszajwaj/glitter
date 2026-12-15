#include "CloudLayer.h"

#include "LayerRegistry.h"

#include <cmath>

namespace glitter::render
{
namespace
{
const LayerRegistration registration { LayerType::of<CloudLayer> ("clouds", "Clouds") };
} // namespace

CloudLayer::CloudLayer()
{
    for (int i = 0; i < maxPuffs; ++i)
    {
        auto& p = puffs[static_cast<size_t> (i)];
        const auto u = static_cast<std::uint32_t> (i) * 11u + 300u;
        p.x = weather::hash01 (u);
        p.y = std::pow (weather::hash01 (u + 1), 0.8f);
        p.size = 0.6f + 0.8f * weather::hash01 (u + 2);
        p.speed = 0.6f + 0.8f * weather::hash01 (u + 3);
        p.shade = weather::hash01 (u + 4);
    }
}

ParamSpecs CloudLayer::getParamSpecs()
{
    return { ParamSpec::number ("cover", "Cloud cover", 0.6f, 0.0f, 1.0f),
             ParamSpec::number ("height", "Cloud band height", 0.45f, 0.1f, 1.0f),
             ParamSpec::number ("speed", "Drift speed", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("size", "Puff size", 1.0f, 0.3f, 3.0f),
             ParamSpec::colour ("colour", "Cloud colour", { 0.16f, 0.17f, 0.22f, 0.85f }),
             ParamSpec::colour ("lit", "Lit underside", { 0.55f, 0.55f, 0.70f, 1.0f }),
             ParamSpec::number ("flash", "Inner flicker", 1.0f, 0.0f, 2.0f),
             ParamSpec::number ("threshold", "Flicker from velocity", 0.6f, 0.0f, 1.0f) };
}

void CloudLayer::applyParams (const LayerParams& p)
{
    cover = p.getNumber ("cover", 0.6f);
    height = p.getNumber ("height", 0.45f);
    speed = p.getNumber ("speed", 1.0f);
    size = p.getNumber ("size", 1.0f);
    colour = p.getColour ("colour");
    lit = p.getColour ("lit");
    flash = p.getNumber ("flash", 1.0f);
    threshold = p.getNumber ("threshold", 0.6f);
}

void CloudLayer::contextCreated (juce::OpenGLContext& context)   { sprites.create (context); }
void CloudLayer::contextClosing()                                 { sprites.release(); }

void CloudLayer::render (const FrameContext& frame)
{
    input.update (frame);

    const auto dt = (float) frame.deltaTime;
    const auto t = (float) std::fmod (frame.time, 100000.0);
    const float w = frame.view.getWidth();
    const float ground = juce::jmax (frame.view.getHeight() * 0.3f, input.getGround());
    const float bandH = ground * height;
    const int count = juce::jlimit (0, maxPuffs, juce::roundToInt ((float) maxPuffs * cover));
    const float baseRadius = juce::jmax (w, ground) * 0.07f * size;
    const float decay = std::exp (-dt / 0.35f);

    // Hard strikes light the puffs nearest above the key (and a little of the rest).
    for (int i = 0; i < input.getNumStrikes(); ++i)
    {
        const auto& strike = input.getStrike (i);

        if (strike.velocity < threshold || flash <= 0.0f)
            continue;

        for (int k = 0; k < count; ++k)
        {
            auto& p = puffs[static_cast<size_t> (k)];
            const float d = std::abs (p.x * w - strike.x) / (w * 0.25f);
            const float g = flash * (0.05f + 0.95f * juce::jmax (0.0f, 1.0f - d)) * (0.6f + random.nextFloat() * 0.6f);

            if (g > p.glow)
            {
                p.glow = g;
                p.glowColour = strike.colour.interpolatedWith ({ 1.0f, 1.0f, 1.0f, 1.0f }, 0.6f);
            }
        }
    }

    const float activity = input.getActivity();

    for (int k = 0; k < count; ++k)
    {
        auto& p = puffs[static_cast<size_t> (k)];
        p.x += speed * p.speed * 0.008f * dt * (0.4f + 0.6f * p.y);   // lower puffs move faster (closer)
        p.x -= std::floor (p.x);
        p.glow *= decay;

        const float r = baseRadius * p.size * (0.8f + 0.4f * p.y);
        const float cy = p.y * bandH;
        const float margin = r * 2.5f;
        const float cx = -margin + p.x * (w + 2.0f * margin);
        const float breathe = 1.0f + 0.06f * std::sin (t * 0.2f * p.speed + p.shade * 10.0f);

        // Under-light from the playing: the note colours below the puff.
        const auto light = input.getLightAt (cx);
        const float under = light.a * 0.35f * (0.3f + 0.7f * p.y) * (0.5f + activity);
        auto body = weather::mixRgb (colour, lit, 0.15f + 0.35f * p.shade * p.y);
        const Rgba dimLight { light.r * 0.45f, light.g * 0.45f, light.b * 0.45f, 1.0f };   // a glow, not a lamp
        body = weather::mixRgb (body, dimLight, juce::jmin (0.4f, under));

        for (int l = 0; l < lumpsPerPuff; ++l)
        {
            const auto u = static_cast<std::uint32_t> (k * lumpsPerPuff + l) * 5u + 900u;
            const float ox = (weather::hash01 (u) - 0.5f) * r * 2.4f;
            const float oy = (weather::hash01 (u + 1) - 0.5f) * r * 0.7f;
            const float rr = r * (0.55f + 0.6f * weather::hash01 (u + 2)) * breathe;
            sprites.addSpot (cx + ox, cy + oy, rr * 1.5f, rr, body.withMultipliedAlpha (0.55f));
        }
    }

    sprites.flush (w, frame.view.getHeight(), false);

    // Inner glow (additive): flicker on hard strikes.
    for (int k = 0; k < count; ++k)
    {
        const auto& p = puffs[static_cast<size_t> (k)];

        if (p.glow < 0.01f)
            continue;

        const float r = baseRadius * p.size * (0.8f + 0.4f * p.y);
        const float margin = r * 2.5f;
        const float cx = -margin + p.x * (w + 2.0f * margin);
        const float flicker = 0.7f + 0.3f * std::sin (t * 47.0f + (float) k);
        sprites.addSpot (cx, p.y * bandH + r * 0.2f, r * 2.2f, r * 1.4f, p.glowColour.withAlpha (0.13f * juce::jmin (1.0f, p.glow) * flicker));
    }

    sprites.flush (w, frame.view.getHeight(), true);
}
} // namespace glitter::render
