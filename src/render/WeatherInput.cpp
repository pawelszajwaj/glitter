#include "WeatherInput.h"

#include "KeyboardLayout.h"
#include "core/KeyboardState.h"

#include <cmath>

namespace glitter::render
{
void WeatherInput::update (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto dt = (float) frame.deltaTime;
    const auto pedal = frame.settings.pedal;
    using PedalDisplay = RenderSettings::PedalDisplay;

    viewWidth = juce::jmax (1.0f, frame.view.getWidth());
    ground = layout.getBounds().getY();
    numStrikes = 0;

    const bool visible = ! layout.getBounds().isEmpty();
    const float rise = 1.0f - std::exp (-dt / 0.04f);
    const float fall = 1.0f - std::exp (-dt / 0.7f);
    int numSounding = 0;

    for (int n = 0; n < 128; ++n)
    {
        const auto& key = frame.keyboard.getKey (n);
        const auto i = static_cast<size_t> (n);

        if (key.pressCount != seenPressCount[i])
        {
            seenPressCount[i] = key.pressCount;

            // Skip stale strikes (e.g. while hidden) and whatever was there before the first frame.
            if (primed && visible && layout.isVisible (n) && frame.time - key.pressTime < 0.25
                && numStrikes < maxStrikesPerFrame)
            {
                strikes[static_cast<size_t> (numStrikes++)] = { n, key.velocity, layout.getKeyCentreX (n), frame.noteColours[i] };
                activity.strike (key.velocity);
            }
        }

        float target = 0.0f;

        if (key.down)
            target = 1.0f;
        else if (key.sustained)
            target = pedal == PedalDisplay::held ? 1.0f : (pedal == PedalDisplay::lines ? 0.5f : 0.0f);

        if (target > 0.0f)
            ++numSounding;

        warmth[i] += (target - warmth[i]) * (target > warmth[i] ? rise : fall);
    }

    primed = true;
    activity.update (dt, numSounding);

    // Light field: each warm key lights the bins around it, fading out over a few keys.
    binLevel.fill (0.0f);
    binR.fill (0.0f);
    binG.fill (0.0f);
    binB.fill (0.0f);

    if (! visible)
        return;

    const float binWidth = viewWidth / (float) numBins;
    const float radius = layout.getWhiteKeyWidth() * 3.0f;

    for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
    {
        const float w = warmth[static_cast<size_t> (n)];

        if (w < 0.01f)
            continue;

        const float x = layout.getKeyCentreX (n);
        const auto& c = frame.noteColours[static_cast<size_t> (n)];
        const int b0 = juce::jmax (0, (int) ((x - radius) / binWidth));
        const int b1 = juce::jmin (numBins - 1, (int) ((x + radius) / binWidth));

        for (int b = b0; b <= b1; ++b)
        {
            const float d = std::abs (((float) b + 0.5f) * binWidth - x) / radius;

            if (d >= 1.0f)
                continue;

            const float k = w * (1.0f - d) * (1.0f - d);
            const auto bi = static_cast<size_t> (b);
            binLevel[bi] += k;
            binR[bi] += c.r * k;
            binG[bi] += c.g * k;
            binB[bi] += c.b * k;
        }
    }
}

Rgba WeatherInput::getLightAt (float x) const noexcept
{
    const float f = juce::jlimit (0.0f, (float) numBins - 1.001f, x / viewWidth * (float) numBins - 0.5f);
    const int b = (int) f;
    const float t = f - (float) b;
    const auto i0 = static_cast<size_t> (b), i1 = static_cast<size_t> (b + 1);

    const float level = binLevel[i0] + (binLevel[i1] - binLevel[i0]) * t;

    if (level < 1.0e-4f)
        return { 1.0f, 1.0f, 1.0f, 0.0f };

    const float r = binR[i0] + (binR[i1] - binR[i0]) * t;
    const float g = binG[i0] + (binG[i1] - binG[i0]) * t;
    const float bl = binB[i0] + (binB[i1] - binB[i0]) * t;
    return { r / level, g / level, bl / level, juce::jmin (1.0f, level) };
}
} // namespace glitter::render
