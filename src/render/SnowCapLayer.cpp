#include "SnowCapLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"
#include "QuadBatch.h"

#include <cmath>

namespace glitter::render
{
namespace
{
const LayerRegistration registration { LayerType::of<SnowCapLayer> ("snowCap", "Snow on the keys") };

constexpr float settlePerSecond = 0.05f;   // at settle 1: a bare key is about half covered after ~15 s
constexpr float meltPerSecond = 1.2f;      // at melt 1: a fully covered key melts in under a second
} // namespace

SnowCapLayer::SnowCapLayer() = default;

ParamSpecs SnowCapLayer::getParamSpecs()
{
    return { ParamSpec::number ("settle", "Snow builds up", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("melt", "Melts on sounding keys", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("thickness", "Snow depth", 0.16f, 0.02f, 0.5f),
             ParamSpec::number ("start", "Snow at start", 0.7f, 0.0f, 1.0f),
             ParamSpec::toggle ("puffs", "Powder on strikes", true),
             ParamSpec::number ("glints", "Glints", 1.0f, 0.0f, 2.0f),
             ParamSpec::colour ("colour", "Snow colour", { 0.95f, 0.97f, 1.0f, 1.0f }) };
}

void SnowCapLayer::applyParams (const LayerParams& p)
{
    settle = p.getNumber ("settle", 1.0f);
    melt = p.getNumber ("melt", 1.0f);
    thickness = p.getNumber ("thickness", 0.16f);
    start = p.getNumber ("start", 0.7f);
    puffs = p.getToggle ("puffs", true);
    glints = p.getNumber ("glints", 1.0f);
    colour = p.getColour ("colour");
}

void SnowCapLayer::contextCreated (juce::OpenGLContext& context)   { sprites.create (context); }
void SnowCapLayer::contextClosing()                                 { sprites.release(); }

void SnowCapLayer::render (const FrameContext& frame)
{
    input.update (frame);

    if (! filled)
    {
        cover.fill (start);
        filled = true;
    }

    const auto dt = (float) frame.deltaTime;
    const auto t = (float) std::fmod (frame.time, 100000.0);
    const float s = frame.scale;
    const auto& layout = frame.layout;
    const auto kb = layout.getBounds();

    if (kb.isEmpty())
        return;

    cover.update (dt, settlePerSecond * settle, meltPerSecond * melt, input.getWarmthArray());

    // Strikes shake snow off the key: a puff of powder thrown up.
    for (int i = 0; i < input.getNumStrikes(); ++i)
    {
        const auto& st = input.getStrike (i);
        const float removed = cover.shake (st.note, 0.35f + 0.5f * st.velocity);

        if (! puffs || removed < 0.01f)
            continue;

        const auto key = layout.getKeyBounds (st.note);
        const int n = 4 + (int) (40.0f * removed * (0.5f + st.velocity));

        for (int k = 0; k < n && numPowder < maxPowder; ++k)
        {
            const float a = rand (-0.9f, 0.9f);
            const float v = rand (40.0f, 160.0f + 260.0f * st.velocity) * s;
            powder[static_cast<size_t> (numPowder++)] = { key.getCentreX() + rand (-0.45f, 0.45f) * key.getWidth(),
                                                         kb.getY() + rand (0.0f, 0.5f) * key.getHeight() * thickness,
                                                         std::sin (a) * v, -std::cos (a) * v, 0.0f, rand (0.6f, 1.3f),
                                                         rand (1.2f, 2.6f) * s };
        }
    }

    // The snow on the keys: white keys first, then black keys on top (as the keyboard draws them).
    const float fullDepth = kb.getHeight() * thickness;
    const auto under = colour.interpolatedWith ({ 0.52f, 0.62f, 0.82f, 1.0f }, 0.7f);

    for (int pass = 0; pass < 2; ++pass)
    {
        for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
        {
            const bool black = KeyboardLayout::isBlackKey (n);

            if (black != (pass == 1))
                continue;

            const float d = cover.getDepth (n);

            if (d < 0.01f)
                continue;

            auto key = layout.getKeyBounds (n).reduced (black ? 0.5f * s : 1.0f * s, 0.0f);
            const float depthPx = fullDepth * std::sqrt (d) * (black ? 0.85f : 1.0f);
            const float a = juce::jmin (1.0f, d * 2.5f);

            // A soft-edged white band at the back of the key: solid on top, thinning towards the player.
            frame.quads.addVerticalGradient ({ key.getX(), key.getY(), key.getWidth(), depthPx },
                                             colour.withMultipliedAlpha (0.95f * a), under.withMultipliedAlpha (0.8f * a));
            frame.quads.addVerticalGradient ({ key.getX(), key.getY() + depthPx, key.getWidth(), depthPx * 0.5f },
                                             under.withMultipliedAlpha (0.85f * a), under.withAlpha (0.0f));

            // A few glints that come and go.
            if (glints > 0.0f)
            {
                for (int g = 0; g < 2; ++g)
                {
                    const auto u = static_cast<std::uint32_t> (n * 4 + g) * 3u + 77u;
                    const float tw = std::sin (t * (0.6f + 1.2f * weather::hash01 (u)) + 30.0f * weather::hash01 (u + 1));

                    if (tw < 0.6f)
                        continue;

                    const float gx = key.getX() + key.getWidth() * (0.15f + 0.7f * weather::hash01 (u + 2));
                    const float gy = key.getY() + depthPx * (0.15f + 0.6f * weather::hash01 (u + 2));
                    const float ga = glints * a * (tw - 0.6f) * 2.5f;
                    sprites.addSpot (gx, gy, 2.2f * s, 2.2f * s, Rgba { 1.0f, 1.0f, 1.0f, 0.9f * ga }, 1.0f);
                }
            }
        }
    }

    frame.quads.flush();

    // Powder: drifts up, slows, falls back and fades.
    const float drag = std::exp (-dt * 2.5f);

    for (int i = 0; i < numPowder;)
    {
        auto& p = powder[static_cast<size_t> (i)];
        p.age += dt;

        if (p.age >= p.life)
        {
            powder[static_cast<size_t> (i)] = powder[static_cast<size_t> (--numPowder)];
            continue;
        }

        p.vx *= drag;
        p.vy = p.vy * drag + 160.0f * s * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;

        const float k = p.age / p.life;
        sprites.addSpot (p.x, p.y, p.size * (1.0f + k), p.size * (1.0f + k), colour.withAlpha (0.8f * (1.0f - k)), 0.4f);
        ++i;
    }

    sprites.flush (frame.view.getWidth(), frame.view.getHeight(), false);
}
} // namespace glitter::render
