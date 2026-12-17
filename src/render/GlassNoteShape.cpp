#include "GlassNoteShape.h"

namespace glitter::render
{
float GlassNoteShape::smoothstep (float t) noexcept
{
    t = juce::jlimit (0.0f, 1.0f, t);
    return t * t * (3.0f - 2.0f * t);
}

float GlassNoteShape::effectiveVelocity (float velocity, float amount) noexcept
{
    return 1.0f - juce::jlimit (0.0f, 1.0f, amount) * (1.0f - juce::jlimit (0.0f, 1.0f, velocity));
}

GlassNoteShape::PedalLook GlassNoteShape::resolvePedal (PedalMode mode, RenderSettings::PedalDisplay appSetting) noexcept
{
    using PedalDisplay = RenderSettings::PedalDisplay;

    switch (mode)
    {
        case PedalMode::held:  return { PedalDisplay::held, heldPedalDim };
        case PedalMode::full:  return { PedalDisplay::held, 1.0f };
        case PedalMode::lines: return { PedalDisplay::lines, heldPedalDim };
        case PedalMode::off:   return { PedalDisplay::off, heldPedalDim };
        case PedalMode::app:   break;
    }

    return { appSetting, heldPedalDim };
}

double GlassNoteShape::removeBefore (const Params& p, const Geometry& g, float margin) noexcept
{
    const auto offView = g.now - (double) ((g.keyTop + margin) / juce::jmax (1.0f, g.pixelsPerSecond));
    return p.noFade ? offView : juce::jmax (offView, g.now - (double) p.fadeTime);
}

GlassPill GlassNoteShape::compute (const NoteTrail& trail, const Params& p, const Geometry& g) noexcept
{
    using PedalDisplay = RenderSettings::PedalDisplay;
    GlassPill pill;

    const auto yAt = [&g] (double t)
    {
        return g.keyTop - (float) juce::jmax (0.0, g.now - t) * g.pixelsPerSecond;
    };

    // With the pedal display off, a note lets go of the key when the finger lifts.
    const bool letGoAtRelease = p.pedal == PedalDisplay::off && trail.released;
    const bool letGo = letGoAtRelease || trail.ended;
    const auto bottom = letGoAtRelease ? yAt (trail.release)
                      : trail.ended    ? yAt (trail.end)
                                       : g.keyTop;

    if (bottom < 0.0f)
        return pill;

    const auto grow = p.growTime > 0.0f ? smoothstep ((float) ((g.now - trail.start) / (double) p.growTime)) : 1.0f;
    auto fade = 1.0f;

    if (letGo && ! p.noFade)
    {
        const auto from = letGoAtRelease ? trail.release : trail.end;
        const auto u = p.fadeTime > 0.0f ? juce::jlimit (0.0f, 1.0f, (float) ((g.now - from) / (double) p.fadeTime)) : 1.0f;
        fade = (1.0f - u) * (1.0f - u);
    }

    const auto brightVelocity = effectiveVelocity (trail.velocity, p.velocityBrightness);
    const auto sizeVelocity = effectiveVelocity (trail.velocity, p.velocitySize);
    pill.brightness = (minBrightness + (1.0f - minBrightness) * brightVelocity) * grow * fade;

    if (pill.brightness <= 0.0f)
        return pill;

    pill.width = g.keyWidth * p.width * (minVelocityWidth + velocityWidthSpan * sizeVelocity)
                 * (growStartWidth + (1.0f - growStartWidth) * grow);

    if (pill.width <= 0.0f)
        return pill;

    // The part held by the pedal after the finger lifted (not with the display off).
    const auto releaseY = (p.pedal != PedalDisplay::off && trail.released)
                              ? juce::jmin (bottom, yAt (trail.release))
                              : bottom;

    if (p.pedal == PedalDisplay::lines && bottom > releaseY)
    {
        pill.bottom = releaseY;
        pill.hasStem = true;
        pill.stemTop = releaseY;
        pill.stemBottom = bottom;
        pill.stemWidth = pill.width * stemWidthRatio;
    }
    else
    {
        pill.bottom = bottom;
    }

    // Never shorter than wide: a short note is an almost square pill.
    pill.top = juce::jmin (yAt (trail.start), pill.bottom - pill.width);
    pill.pedalFrom = p.pedal == PedalDisplay::held ? juce::jlimit (pill.top, pill.bottom, releaseY) : pill.bottom;
    pill.visible = true;
    return pill;
}
} // namespace glitter::render
