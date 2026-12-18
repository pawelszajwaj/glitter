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
             ParamSpec::number ("react", "Follows the music (0 = steady)", 0.0f, 0.0f, 2.0f),
             ParamSpec::number ("wisp", "Wisps (grains rise in curved strands)", 0.0f, 0.0f, 1.0f),
             ParamSpec::number ("sparkle", "Sparkle (a few bright grains)", 0.0f, 0.0f, 1.0f),
             ParamSpec::number ("trail", "Tails on bright grains", 0.0f, 0.0f, 1.0f),
             ParamSpec::number ("streaks", "Bright streaks", 0.0f, 0.0f, 1.0f),
             ParamSpec::number ("haze", "Soft glow where dust gathers", 0.0f, 0.0f, 1.0f),
             ParamSpec::number ("colourLag", "Colour lag (seconds)", 0.0f, 0.0f, 20.0f) };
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
    wisp = juce::jlimit (0.0f, 1.0f, p.getNumber ("wisp", 0.0f));
    sparkle = juce::jlimit (0.0f, 1.0f, p.getNumber ("sparkle", 0.0f));
    trail = juce::jlimit (0.0f, 1.0f, p.getNumber ("trail", 0.0f));
    streaks = juce::jlimit (0.0f, 1.0f, p.getNumber ("streaks", 0.0f));
    haze = juce::jlimit (0.0f, 1.0f, p.getNumber ("haze", 0.0f));
    colourLag = juce::jlimit (0.0f, (float) ColourHistory::span(), p.getNumber ("colourLag", 0.0f));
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

    // Another palette (a setup switch, an edit): colourLag must not bring back the old one's colours.
    const auto& theme = frame.settings.theme;

    if (theme.palette != historyPalette || theme.colouring != historyColouring)
    {
        colourHistory->clear();
        historyPalette = theme.palette;
        historyColouring = theme.colouring;
    }

    colourHistory->push (frame.time, frame.driftColour);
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
    const bool hazeOn = haze > 0.0f;

    if (hazeOn)
        hazeGrid->begin (frame.view.getX(), frame.view.getY(), frame.view.getWidth(),
                         juce::jmax (1.0f, frame.layout.getBounds().getY() - frame.view.getY()));

    for (const auto& m : *field)
    {
        const float fade = DustField::fadeAt (m.age, m.life);

        if (fade <= 0.002f)
            continue;

        // Twinkle: each grain flares now and then at its own pace.
        const float w = 0.5f + 0.5f * DustField::fastSin (t * (2.0f + 3.5f * m.sparkPhase) + m.sparkPhase * 40.0f);
        const float w2 = w * w;
        const float flare = (1.0f - twinkle) + twinkle * (0.35f + 1.6f * w2 * w2 * w2);
        const float alpha = juce::jmin (1.0f, m.brightness * brightness * music * fade * flare);

        if (alpha <= 0.002f)
            continue;

        const float radius = juce::jmax (1.0f, m.size * 1.4f) * (1.0f + 0.3f * m.glint);
        const Rgba colour { m.r, m.g, m.b, alpha };
        sprites.addSpot (m.x, m.y, radius, radius, colour, 0.5f + 0.5f * m.glint);

        if (m.trail > 0.0f)
        {
            // Tail: head -> first follower brighter, first -> second fainter and thinner.
            const float dx = m.x - m.tail1x, dy = m.y - m.tail1y;

            if (dx * dx + dy * dy > 0.25f)
            {
                const float tailWidth = juce::jmax (0.6f, radius * 0.5f);
                sprites.addStreak (m.tail1x, m.tail1y, m.x, m.y, tailWidth, colour.withMultipliedAlpha (0.6f), 0.3f * m.glint);
                sprites.addStreak (m.tail2x, m.tail2y, m.tail1x, m.tail1y, tailWidth * 0.75f, colour.withMultipliedAlpha (0.3f));
            }
        }

        if (hazeOn)
            hazeGrid->add (m.x, m.y, alpha, m.r, m.g, m.b);
    }

    if (hazeOn)
        drawHaze (frame);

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
            // The colour at the strike, kept; with colourLag, the drift colour from a while ago.
            strikeColour[idx] = lighter (colourLag > 0.0f
                                             ? colourHistory->at (frame.time - colourLag, frame.driftColour)
                                             : frame.noteColours[idx]);
            heldDebt[idx] = columnDebt[idx] = 0.0f;

            if (wisp > 0.0f)
            {
                wispHeading[idx] = rand (-0.55f, 0.55f) * wisp;
                wispBend[idx] = rand (-0.45f, 0.45f) * wisp;
                wispPhase[idx] = random.nextFloat();
            }

            if (visible && frame.time - key.pressTime < strikeWindow)
            {
                // A small, soft puff: grains appear almost still, only nudged upward.
                const auto bounds = layout.getKeyBounds (n);
                const int count = juce::roundToInt (overall * (3.0f + 14.0f * key.velocity));
                const float spread = 0.45f * (1.0f - 0.6f * wisp);   // wisps start narrow

                for (int i = 0; i < count; ++i)
                    spawnMote (bounds.getCentreX() + rand (-spread, spread) * bounds.getWidth(),
                               top - rand (0.0f, 6.0f) * s,
                               rand (-12.0f, 12.0f) * s, -rand (4.0f, 16.0f + 20.0f * key.velocity) * s,
                               life * rand (0.7f, 1.3f), 0.55f + 0.45f * key.velocity, 1.0f,
                               strikeColour[idx], s, idx, true);

                if (streaks > 0.0f)
                {
                    // Now and then a strike flicks out one or two bright grains with tails.
                    const float chance = streaks * (0.25f + 0.75f * key.velocity) * juce::jmin (1.0f, overall);

                    for (float c = chance; c > 0.0f; c -= 1.0f)
                        if (random.nextFloat() < c)
                            spawnStreak (bounds.getCentreX() + rand (-0.3f, 0.3f) * bounds.getWidth(),
                                         top - rand (2.0f, 10.0f) * s, key.velocity, strikeColour[idx], s, idx);
                }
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
                       strikeColour[idx], s, idx, true);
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
                       strikeColour[idx], s, idx, false);
        }
    }
}

void DustLayer::spawnMote (float x, float y, float vx, float vy, float lifeSeconds, float bright,
                           float freedom, const Rgba& colour, float s, size_t key, bool onWisp)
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
    m.sparkPhase = m.phase;
    m.r = colour.r;
    m.g = colour.g;
    m.b = colour.b;
    m.brightness = bright;
    m.freedom = freedom;

    // V-019. Extra random numbers only when a feature is on, so the default look is unchanged.
    if (onWisp && wisp > 0.0f)
    {
        m.heading = wispHeading[key] + rand (-0.06f, 0.06f);
        m.bend = wispBend[key];
        m.speed = 1.0f + rand (-0.45f, 0.45f) * wisp;   // the spread strings the grains out
        // One swirl for the whole wisp (a little jitter lets it fray), and a calmer birth push.
        m.phase = wispPhase[key] + rand (-0.03f, 0.03f) * (2.0f - wisp);
        m.vx *= 1.0f - 0.7f * wisp;
    }

    if (sparkle > 0.0f)
    {
        if (random.nextFloat() < 0.1f * sparkle)
        {
            m.glint = 1.0f;
            m.brightness = juce::jmin (1.0f, bright * (1.0f + 1.5f * sparkle));
            m.trail = 0.12f * trail;
        }
        else
        {
            m.brightness = bright * (1.0f - 0.5f * sparkle);
        }
    }

    field->spawn (m);
}

void DustLayer::spawnStreak (float x, float y, float velocity, const Rgba& colour, float s, size_t key)
{
    // A grain flicked out fast along a curved path; it slows down quickly, its tail shows the curve.
    DustMote m;
    m.x = x;
    m.y = y;
    m.heading = juce::jlimit (-1.0f, 1.0f, wispHeading[key] + rand (-0.5f, 0.5f));
    m.bend = rand (-0.9f, 0.9f);
    m.speed = rand (1.2f, 2.0f);
    const float push = rise * s * rand (2.5f, 4.5f) * (0.6f + 0.4f * velocity);
    m.vx = DustField::fastSin (m.heading) * push;
    m.vy = -DustField::fastCos (m.heading) * push;
    m.life = rand (0.8f, 1.5f);
    m.size = rand (1.0f, 1.6f) * size * s;
    m.phase = wispPhase[key];
    m.sparkPhase = random.nextFloat();
    m.r = colour.r;
    m.g = colour.g;
    m.b = colour.b;
    m.brightness = 1.0f;
    m.freedom = 0.3f;
    m.glint = 1.0f;
    m.trail = 0.07f + 0.1f * trail;
    field->spawn (m);
}

void DustLayer::drawHaze (const FrameContext& frame)
{
    hazeGrid->finish ((float) frame.deltaTime);

    const float rx = hazeGrid->cellWidth() * 2.4f, ry = hazeGrid->cellHeight() * 2.4f;   // wide overlap: no grid shows
    const float strength = 0.12f * haze * brightness;

    for (int row = 0; row < DustHaze::rows; ++row)
        for (int col = 0; col < DustHaze::columns; ++col)
        {
            const float glow = hazeGrid->glowAt (col, row);

            if (glow > 0.01f)
                sprites.addSpot (hazeGrid->centreX (col), hazeGrid->centreY (row), rx, ry,
                                 hazeGrid->colourAt (col, row).withAlpha (juce::jmin (0.5f, glow * strength)));
        }
}
} // namespace glitter::render
