#include "FogLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"

#include <cmath>

namespace glitter::render
{
namespace
{
const LayerRegistration registration { LayerType::of<FogLayer> ("fog", "Fog") };
} // namespace

FogLayer::FogLayer()
{
    for (int i = 0; i < numPuffs; ++i)
    {
        auto& p = puffs[static_cast<size_t> (i)];
        const auto u = static_cast<std::uint32_t> (i) * 9u + 5000u;
        p.band = i / puffsPerBand;
        p.x = weather::hash01 (u);
        p.y = weather::hash01 (u + 1);
        p.size = 0.7f + 0.6f * weather::hash01 (u + 2);
        p.speed = 0.7f + 0.6f * weather::hash01 (u + 3);
        p.phase = weather::hash01 (u + 4) * juce::MathConstants<float>::twoPi;
    }
}

ParamSpecs FogLayer::getParamSpecs()
{
    return { ParamSpec::number ("density", "Thickness", 1.0f, 0.0f, 2.0f),
             ParamSpec::number ("height", "Fog height", 0.6f, 0.2f, 1.0f),
             ParamSpec::number ("speed", "Drift speed", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("wind", "Wind", 0.5f, -2.0f, 2.0f),
             ParamSpec::colour ("colour", "Mist colour", { 0.62f, 0.68f, 0.74f, 0.22f }),
             ParamSpec::number ("light", "Notes light the mist", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("push", "Notes push the mist aside", 1.0f, 0.0f, 3.0f) };
}

void FogLayer::applyParams (const LayerParams& p)
{
    density = p.getNumber ("density", 1.0f);
    height = p.getNumber ("height", 0.6f);
    speed = p.getNumber ("speed", 1.0f);
    wind = p.getNumber ("wind", 0.5f);
    colour = p.getColour ("colour");
    light = p.getNumber ("light", 1.0f);
    push = p.getNumber ("push", 1.0f);
}

void FogLayer::contextCreated (juce::OpenGLContext& context)   { sprites.create (context); }
void FogLayer::contextClosing()                                 { sprites.release(); }

void FogLayer::render (const FrameContext& frame)
{
    input.update (frame);

    const auto dt = (float) frame.deltaTime;
    const auto t = (float) std::fmod (frame.time, 100000.0);
    const float w = frame.view.getWidth(), h = frame.view.getHeight();
    const float ground = input.getGround();
    const auto& layout = frame.layout;

    if (ground <= 1.0f || density <= 0.0f)
        return;

    const float fogTop = ground * (1.0f - height);
    const float span = ground - fogTop;
    const float baseRadius = juce::jmax (w * 0.11f, span * 0.45f);

    // Mist: alpha-blended puffs, low band densest and fastest.
    for (auto& p : puffs)
    {
        const float bandDepth = (float) p.band / (float) (numBands - 1);   // 0 low – 1 high
        p.x += wind * speed * p.speed * 0.006f * (1.0f - 0.5f * bandDepth) * dt;
        p.x -= std::floor (p.x);

        const float r = baseRadius * p.size * (1.0f - 0.25f * bandDepth)
                        * (1.0f + 0.08f * std::sin (t * 0.15f * p.speed + p.phase));
        const float margin = r * 1.2f;
        float cx = -margin + p.x * (w + 2.0f * margin);
        const float lift = 0.15f + 0.85f * (bandDepth * 0.75f + p.y * 0.25f);
        const float cy = ground - span * lift * 0.85f + std::sin (t * 0.1f * p.speed + p.phase * 2.0f) * span * 0.04f;

        // Pushed aside by the light around it, and thinned where it is lit.
        const float probe = r * 0.5f;
        const auto here = input.getLightAt (cx);
        const float leftLight = input.getLightAt (cx - probe).a, rightLight = input.getLightAt (cx + probe).a;
        cx += (leftLight - rightLight) * push * r * 0.5f;

        const float clear = juce::jlimit (0.0f, 0.85f, here.a * push * 0.5f * (1.0f - 0.5f * bandDepth));
        auto c = weather::mixRgb (colour, here, juce::jmin (0.7f, here.a * light * 0.45f));
        c.a = colour.a * density * (1.0f - 0.35f * bandDepth) * (1.0f - clear);

        sprites.addSpot (cx, cy, r * 1.6f, r * 0.55f, c);
    }

    // A dense, low ground mist hugging the keys.
    for (int i = 0; i < 10; ++i)
    {
        const auto u = static_cast<std::uint32_t> (i) * 3u + 7000u;
        const float x = std::fmod (weather::hash01 (u) + t * 0.004f * speed * wind * (0.8f + 0.4f * weather::hash01 (u + 1)) + 10.0f, 1.0f)
                        * (w * 1.3f) - w * 0.15f;
        const auto here = input.getLightAt (x);
        const float clear = juce::jlimit (0.0f, 0.8f, here.a * push * 0.6f);
        auto c = weather::mixRgb (colour, here, juce::jmin (0.7f, here.a * light * 0.5f));
        c.a = colour.a * density * 1.2f * (1.0f - clear);
        sprites.addSpot (x, ground - span * 0.05f, w * 0.14f, span * 0.16f, c);
    }

    sprites.flush (w, h, false);

    // Light from inside: each sounding note glows through the mist above its key.
    if (light > 0.0f)
    {
        for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
        {
            const float warm = input.getWarmth (n);

            if (warm < 0.02f)
                continue;

            const float x = layout.getKeyCentreX (n);
            const auto& nc = frame.noteColours[static_cast<size_t> (n)];
            const float glowR = layout.getWhiteKeyWidth() * 3.5f;
            sprites.addSpot (x, ground - span * 0.25f, glowR, span * 0.45f, nc.withAlpha (0.10f * warm * light * density));
            sprites.addSpot (x, ground - span * 0.08f, glowR * 0.6f, span * 0.15f, nc.withAlpha (0.16f * warm * light));
        }

        sprites.flush (w, h, true);
    }
}
} // namespace glitter::render
