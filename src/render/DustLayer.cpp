#include "DustLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"
#include "core/KeyboardState.h"

#include <cmath>

namespace glitter::render
{
namespace
{
/** V-013: how much the music scales dust amount and brightness. react 1: quiet x0.4, loud x1.6. */
float musicFactor (float react, float loudness) noexcept
{
    return juce::jmax (0.1f, 1.0f + react * (1.2f * loudness - 0.6f));
}

const LayerRegistration registration { LayerType::of<DustLayer> ("dust", "Dust (fine glitter)") };

constexpr float lighten = 0.3f;        // mix the note colour this much towards white
constexpr float pedalLifeScale = 1.5f;
constexpr float strikeWindow = 0.25f;  // older strikes (e.g. while hidden) make no puff

Rgba lighter (Rgba c) noexcept
{
    return { c.r + (1.0f - c.r) * lighten, c.g + (1.0f - c.g) * lighten, c.b + (1.0f - c.b) * lighten, 1.0f };
}
} // namespace

DustLayer::DustLayer() = default;

ParamSpecs DustLayer::getParamSpecs()
{
    return { ParamSpec::number ("amount", "Amount of dust", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("size", "Grain size", 1.0f, 0.3f, 3.0f),
             ParamSpec::number ("life", "Lingers for (seconds)", 3.0f, 0.5f, 8.0f),
             ParamSpec::number ("rise", "Rise speed (px/s)", 50.0f, 0.0f, 150.0f),
             ParamSpec::number ("curl", "Swirl", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("sway", "Side-to-side wave", 0.5f, 0.0f, 3.0f),
             ParamSpec::number ("twinkle", "Twinkle", 0.5f, 0.0f, 1.0f),
             ParamSpec::number ("brightness", "Brightness", 1.0f, 0.0f, 3.0f),
             ParamSpec::toggle ("heldColumn", "Column of dust above held notes", false),
             ParamSpec::number ("react", "Follows the music (0 = steady)", 0.0f, 0.0f, 2.0f) };
}

void DustLayer::applyParams (const LayerParams& p)
{
    amount = p.getNumber ("amount", 1.0f);
    size = p.getNumber ("size", 1.0f);
    life = p.getNumber ("life", 3.0f);
    rise = p.getNumber ("rise", 50.0f);
    curl = p.getNumber ("curl", 1.0f);
    sway = p.getNumber ("sway", 0.5f);
    twinkle = p.getNumber ("twinkle", 0.5f);
    brightness = p.getNumber ("brightness", 1.0f);
    heldColumn = p.getToggle ("heldColumn", false);
    react = p.getNumber ("react", 0.0f);
}

void DustLayer::contextCreated (juce::OpenGLContext& context)   { sprites.create (context); }
void DustLayer::contextClosing()                                 { sprites.release(); }

void DustLayer::render (const FrameContext& frame)
{
    const auto dt = (float) frame.deltaTime;
    const float s = frame.scale;

    // Pedal down: dust ages more slowly, i.e. lingers 1.5× longer. Eased so nothing jumps.
    const float targetRate = frame.keyboard.isPedalDown() ? 1.0f / pedalLifeScale : 1.0f;
    ageRate += (targetRate - ageRate) * (1.0f - std::exp (-dt * 3.0f));

    emit (frame);

    DustField::Motion motion;
    motion.rise = rise * s;
    motion.curl = curl;
    motion.sway = sway;
    motion.scale = s;
    motion.ageRate = ageRate;
    field->update (dt, frame.time, motion, frame.view.getY() - 10.0f * s);

    const float t = (float) std::fmod (frame.time, 10000.0);
    const float music = musicFactor (react, frame.loudness);

    for (const auto& m : *field)
    {
        const float fade = DustField::fadeAt (m.age, m.life);

        if (fade <= 0.002f)
            continue;

        // Twinkle: each grain flares now and then at its own pace.
        const float w = 0.5f + 0.5f * DustField::fastSin (t * (2.0f + 3.5f * m.phase) + m.phase * 40.0f);
        const float w2 = w * w;
        const float sparkle = (1.0f - twinkle) + twinkle * (0.35f + 1.6f * w2 * w2 * w2);
        const float alpha = juce::jmin (1.0f, m.brightness * brightness * music * fade * sparkle);

        if (alpha <= 0.002f)
            continue;

        const float radius = juce::jmax (1.0f, m.size * 1.4f);
        sprites.addSpot (m.x, m.y, radius, radius, { m.r, m.g, m.b, alpha }, 0.5f);
    }

    sprites.flush (frame.view.getWidth(), frame.view.getHeight(), true);
}

void DustLayer::emit (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const float s = frame.scale;
    const float dt = (float) frame.deltaTime;
    // Thinned out as the pool fills, so even at the maximum the dust never stops abruptly.
    const float overall = amount * juce::jlimit (0.0f, 2.0f, frame.settings.particleAmount)
                          * musicFactor (react, frame.loudness)
                          * (1.0f - field->getCrowding());
    const bool visible = ! layout.getBounds().isEmpty() && overall > 0.0f;
    const float top = layout.getBounds().getY();
    const float columnHeight = juce::jmax (0.0f, (top - frame.view.getY()) * 0.45f);

    using PedalDisplay = RenderSettings::PedalDisplay;
    const auto pedal = frame.settings.pedal;

    for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
    {
        const auto& key = frame.keyboard.getKey (n);
        const auto idx = static_cast<size_t> (n);

        if (key.pressCount != seenPressCount[idx])
        {
            seenPressCount[idx] = key.pressCount;
            strikeColour[idx] = lighter (frame.noteColours[idx]);   // the colour at the strike, kept
            heldDebt[idx] = columnDebt[idx] = 0.0f;

            if (visible && frame.time - key.pressTime < strikeWindow)
            {
                // A small, soft puff: grains appear almost still, only nudged upward.
                const auto bounds = layout.getKeyBounds (n);
                const int count = juce::roundToInt (overall * (3.0f + 14.0f * key.velocity));

                for (int i = 0; i < count; ++i)
                    spawnMote (bounds.getCentreX() + rand (-0.45f, 0.45f) * bounds.getWidth(),
                               top - rand (0.0f, 6.0f) * s,
                               rand (-12.0f, 12.0f) * s, -rand (4.0f, 16.0f + 20.0f * key.velocity) * s,
                               life * rand (0.7f, 1.3f), 0.55f + 0.45f * key.velocity, 1.0f,
                               strikeColour[idx], s);
            }
        }

        const bool pedalOnly = ! key.down;

        if (! visible || ! key.isSounding() || (pedalOnly && pedal == PedalDisplay::off))
            continue;

        const float faint = (pedalOnly && pedal == PedalDisplay::lines) ? 0.4f : 1.0f;
        const auto bounds = layout.getKeyBounds (n);

        // A few grains per second along the bottom of the held note.
        heldDebt[idx] += overall * (2.0f + 4.0f * key.velocity) * faint * dt;

        while (heldDebt[idx] >= 1.0f)
        {
            heldDebt[idx] -= 1.0f;
            spawnMote (bounds.getCentreX() + rand (-0.4f, 0.4f) * bounds.getWidth(),
                       top - rand (0.0f, 3.0f) * s,
                       rand (-4.0f, 4.0f) * s, -rand (2.0f, 8.0f) * s,
                       life * rand (0.7f, 1.3f), (0.45f + 0.4f * key.velocity) * faint, 1.0f,
                       strikeColour[idx], s);
        }

        if (! heldColumn || columnHeight <= 0.0f)
            continue;

        // Faint column: grains appear anywhere above the key (more near it) and barely swirl.
        columnDebt[idx] += overall * 7.0f * faint * dt;

        while (columnDebt[idx] >= 1.0f)
        {
            columnDebt[idx] -= 1.0f;
            const float k = random.nextFloat();
            spawnMote (bounds.getCentreX() + rand (-0.15f, 0.15f) * bounds.getWidth(),
                       top - columnHeight * k * k,
                       0.0f, 0.0f,
                       rand (1.0f, 2.2f), 0.3f * faint, 0.12f,
                       strikeColour[idx], s);
        }
    }
}

void DustLayer::spawnMote (float x, float y, float vx, float vy, float lifeSeconds, float bright,
                           float freedom, const Rgba& colour, float s)
{
    DustMote m;
    m.x = x;
    m.y = y;
    m.vx = vx;
    m.vy = vy;
    m.life = lifeSeconds;
    const float r = random.nextFloat();
    m.size = (1.0f + 2.0f * r * r) * size * s;   // 1–3 px, mostly fine
    m.phase = random.nextFloat();
    m.r = colour.r;
    m.g = colour.g;
    m.b = colour.b;
    m.brightness = bright;
    m.freedom = freedom;
    field->spawn (m);
}
} // namespace glitter::render
