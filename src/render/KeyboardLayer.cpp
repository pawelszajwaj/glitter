#include "KeyboardLayer.h"

#include "KeyboardLayout.h"
#include "core/KeyboardState.h"

namespace glitter::render
{
namespace
{
constexpr double releaseFadeSeconds = 0.18;
constexpr float sustainedLevel = 0.6f;    // sustained keys glow dimmer than held ones
constexpr float glowHeightLogical = 46.0f;
} // namespace

KeyboardLayer::Light KeyboardLayer::getLight (int note, const FrameContext& frame) const noexcept
{
    const auto& key = frame.keyboard.getKey (note);

    if (key.pressCount == 0)
        return {};

    const float strength = 0.35f + 0.65f * key.velocity;

    const auto& noteColour = frame.noteColours[static_cast<size_t> (note)];
    const auto& sustainedColour = frame.settings.theme.sustained;

    if (key.down)
        return { strength, noteColour };

    if (key.sustained)
        return { strength * sustainedLevel, sustainedColour };

    // Short fade-out after the note stops sounding, in the colour it had last.
    const auto fade = 1.0 - (frame.time - key.endTime) / releaseFadeSeconds;

    if (fade <= 0.0)
        return {};

    const bool endedByPedal = key.endTime > key.releaseTime + 1.0e-6;
    const float level = endedByPedal ? strength * sustainedLevel : strength;
    return { level * (float) juce::jmin (1.0, fade), endedByPedal ? sustainedColour : noteColour };
}

void KeyboardLayer::render (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    auto& quads = frame.quads;
    const auto area = layout.getBounds();

    if (area.isEmpty())
        return;

    const float px = juce::jmax (1.0f, std::round (frame.scale));
    const float glowHeight = glowHeightLogical * frame.scale;
    const int lo = layout.getLowestNote(), hi = layout.getHighestNote();
    const auto& theme = frame.settings.theme;

    quads.addRect (area, theme.keyBed);

    // Glow above lit keys.
    for (int n = lo; n <= hi; ++n)
    {
        const auto light = getLight (n, frame);

        if (light.amount <= 0.0f)
            continue;

        const auto key = layout.getKeyBounds (n);
        const auto glow = juce::Rectangle<float> (key.getX(), area.getY() - glowHeight * light.amount,
                                                  key.getWidth(), glowHeight * light.amount);
        quads.addVerticalGradient (glow, light.colour.withAlpha (0.0f), light.colour.withAlpha (0.5f * light.amount));
    }

    // White keys.
    for (int n = lo; n <= hi; ++n)
    {
        if (KeyboardLayout::isBlackKey (n))
            continue;

        const auto key = layout.getKeyBounds (n).withTrimmedRight (px);
        const auto light = getLight (n, frame);

        auto top = theme.whiteKeyTop, bottom = theme.whiteKeyBottom;

        if (light.amount > 0.0f)
        {
            top = top.interpolatedWith (light.colour, light.amount);
            bottom = bottom.interpolatedWith (light.colour, light.amount * 0.75f);
        }

        quads.addVerticalGradient (key, top, bottom);
    }

    // Black keys on top.
    for (int n = lo; n <= hi; ++n)
    {
        if (! KeyboardLayout::isBlackKey (n))
            continue;

        const auto key = layout.getKeyBounds (n);
        const auto light = getLight (n, frame);

        auto top = theme.blackKeyTop, bottom = theme.blackKeyBottom;

        if (light.amount > 0.0f)
        {
            top = top.interpolatedWith (light.colour, light.amount * 0.8f);
            bottom = bottom.interpolatedWith (light.colour, light.amount);
        }

        quads.addVerticalGradient (key, top, bottom);
    }

    // Rail along the top edge of the keys.
    quads.addRect ({ area.getX(), area.getY(), area.getWidth(), 3.0f * px }, theme.rail);
}
} // namespace glitter::render
