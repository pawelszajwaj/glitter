#include "MotesLayer.h"

#include "LayerRegistry.h"

#include <cmath>

namespace glitter::render
{
namespace
{
const LayerRegistration registration { LayerType::of<MotesLayer> ("motes", "Dust motes") };

constexpr int ambientPerDensity = 260;   // motes in the air at density 1
} // namespace

MotesLayer::MotesLayer() = default;

ParamSpecs MotesLayer::getParamSpecs()
{
    return { ParamSpec::number ("density", "Motes in the air", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("stir", "Stirred up by strikes", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("size", "Mote size", 1.0f, 0.3f, 3.0f),
             ParamSpec::number ("speed", "Drift speed", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("rise", "Rise", 0.3f, -1.0f, 2.0f),
             ParamSpec::colour ("colour", "Mote colour", { 1.0f, 0.85f, 0.6f, 0.7f }),
             ParamSpec::number ("glow", "Notes light the motes", 1.0f, 0.0f, 2.0f) };
}

void MotesLayer::applyParams (const LayerParams& p)
{
    density = p.getNumber ("density", 1.0f);
    stir = p.getNumber ("stir", 1.0f);
    size = p.getNumber ("size", 1.0f);
    speed = p.getNumber ("speed", 1.0f);
    rise = p.getNumber ("rise", 0.3f);
    colour = p.getColour ("colour");
    glow = p.getNumber ("glow", 1.0f);
}

void MotesLayer::contextCreated (juce::OpenGLContext& context)   { sprites.create (context); }
void MotesLayer::contextClosing()                                 { sprites.release(); }

void MotesLayer::render (const FrameContext& frame)
{
    input.update (frame);

    const auto dt = (float) frame.deltaTime;
    const auto t = (float) std::fmod (frame.time, 100000.0);
    const float s = frame.scale;
    const float w = frame.view.getWidth(), h = frame.view.getHeight();
    const float ground = input.getGround();

    if (ground <= 1.0f)
        return;

    // Keep the ambient population topped up; they live long and fade in and out.
    const int wantAmbient = juce::jmin (maxMotes / 2, (int) ((float) ambientPerDensity * density));

    // Slots [0, numAmbient) are ambient, the rest were stirred up by strikes.
    while (numAmbient < wantAmbient && numMotes < maxMotes)
    {
        motes[static_cast<size_t> (numMotes++)] = motes[static_cast<size_t> (numAmbient)];
        motes[static_cast<size_t> (numAmbient++)] = { rand (0.0f, w), rand (0.0f, ground), 0.0f, 0.0f,
                                                      0.0f, rand (6.0f, 16.0f), rand (0.6f, 1.6f) * s * size,
                                                      rand (0.0f, 6.28f), colour, 0.0f };
    }

    while (numAmbient > wantAmbient)
    {
        motes[static_cast<size_t> (--numAmbient)] = motes[static_cast<size_t> (--numMotes)];
    }

    // Strikes lift a little cloud of motes in the note colour.
    for (int i = 0; i < input.getNumStrikes() && stir > 0.0f; ++i)
    {
        const auto& st = input.getStrike (i);
        const int n = (int) ((4.0f + 16.0f * st.velocity) * stir);

        for (int k = 0; k < n && numMotes < maxMotes; ++k)
            motes[static_cast<size_t> (numMotes++)] = { st.x + rand (-12.0f, 12.0f) * s, ground - rand (0.0f, 10.0f) * s,
                                                        rand (-40.0f, 40.0f) * s, -rand (40.0f, 140.0f + 120.0f * st.velocity) * s,
                                                        0.0f, rand (2.0f, 4.5f), rand (0.8f, 2.0f) * s * size,
                                                        rand (0.0f, 6.28f), st.colour, 0.8f };
    }

    const float drag = std::exp (-dt * 0.9f);

    for (int i = 0; i < numMotes;)
    {
        auto& m = motes[static_cast<size_t> (i)];
        const bool ambient = i < numAmbient;
        m.age += dt;

        if (m.age >= m.life || m.y < -20.0f * s || m.y > ground + 10.0f * s)
        {
            // Ambient motes are respawned in place of the dead one (keeps the first numAmbient slots ambient).
            if (ambient)
            {
                m = { rand (0.0f, w), rand (0.0f, ground), 0.0f, 0.0f, 0.0f, rand (6.0f, 16.0f),
                      rand (0.6f, 1.6f) * s * size, rand (0.0f, 6.28f), colour, 0.0f };
                ++i;
                continue;
            }

            m = motes[static_cast<size_t> (--numMotes)];
            continue;
        }

        // Lazy wandering: two slow sine drifts, an upward float, and whatever a strike gave it.
        const float wx = std::sin (t * 0.31f + m.phase) + 0.6f * std::sin (t * 0.73f + m.phase * 2.3f);
        const float wy = std::cos (t * 0.27f + m.phase * 1.7f);
        m.vx *= drag;
        m.vy *= drag;
        m.x += (wx * 9.0f * s * speed + m.vx) * dt;
        m.y += (wy * 6.0f * s * speed - rise * 10.0f * s * speed + m.vy) * dt;

        if (m.x < -10.0f) m.x += w + 20.0f;
        if (m.x > w + 10.0f) m.x -= w + 20.0f;

        const float k = m.age / m.life;
        const float fade = juce::jmin (1.0f, juce::jmin (m.age / 0.8f, (1.0f - k) * 4.0f));
        const float glint = 0.55f + 0.45f * std::sin (t * 2.2f + m.phase * 5.0f);
        const auto light = input.getLightAt (m.x);
        const float nearGround = juce::jlimit (0.0f, 1.0f, m.y / ground);
        const float lit = juce::jmin (1.0f, light.a * glow * nearGround);
        auto c = weather::mixRgb (colour, m.tint, m.tintAmount * (1.0f - k * 0.5f));
        c = weather::mixRgb (c, light, lit * 0.6f);
        c.a = colour.a * fade * glint * (1.0f + 1.5f * lit) * (ambient ? 1.0f : 1.3f);

        sprites.addSpot (m.x, m.y, m.size * 2.2f, m.size * 2.2f, c, 0.6f);
        ++i;
    }

    sprites.flush (w, h, true);
}
} // namespace glitter::render
