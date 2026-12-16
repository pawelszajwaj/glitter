#include "KeyboardLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"
#include "core/KeyboardState.h"

namespace glitter::render
{
namespace
{
constexpr float sustainedLevel = 0.6f;    // PedalDisplay::lines: pedal-held keys glow dimmer
constexpr float glowHeightLogical = 46.0f;

const LayerRegistration registration { LayerType::of<KeyboardLayer> (KeyboardLayer::typeId, "Keyboard") };

Rgba darker (Rgba c, float amount) noexcept
{
    return { c.r * amount, c.g * amount, c.b * amount, c.a };
}
} // namespace

ParamSpecs KeyboardLayer::getParamSpecs()
{
    const KeyboardLayer d;   // defaults live in the members
    return { ParamSpec::toggle ("lightKeys", "Keys light up when pressed", d.lightKeys),
             ParamSpec::number ("lightStrength", "Key light strength", d.lightStrength, 0.0f, 1.5f),
             ParamSpec::choice ("colourSource", "Light colour", { "note", "custom" }, d.colourSource),
             ParamSpec::colour ("customColour", "Custom light colour", d.lightColour),
             ParamSpec::toggle ("glow", "Glow above lit keys", d.glow),
             ParamSpec::number ("glowStrength", "Glow strength", d.glowStrength, 0.0f, 3.0f),
             ParamSpec::number ("glowHeight", "Glow height", d.glowHeight, 0.2f, 4.0f),
             ParamSpec::number ("releaseFade", "Key light fade (s)", d.releaseFade, 0.05f, 3.0f),
             ParamSpec::toggle ("releaseEasing", "Ease the key light fade", d.releaseEasing),
             ParamSpec::choice ("keyColours", "Key colours", { "theme", "custom" }, d.keyColours),
             ParamSpec::colour ("whiteKeys", "White keys (custom)", d.whiteKeys),
             ParamSpec::colour ("blackKeys", "Black keys (custom)", d.blackKeys) };
}

void KeyboardLayer::applyParams (const LayerParams& p)
{
    lightKeys = p.getToggle ("lightKeys", true);
    lightStrength = p.getNumber ("lightStrength", 1.0f);
    colourSource = p.getChoice ("colourSource", noteColour);
    lightColour = p.getColour ("customColour", lightColour);
    glow = p.getToggle ("glow", true);
    glowStrength = p.getNumber ("glowStrength", 1.0f);
    glowHeight = p.getNumber ("glowHeight", 1.0f);
    releaseFade = p.getNumber ("releaseFade", 0.18f);
    releaseEasing = p.getToggle ("releaseEasing", false);
    keyColours = p.getChoice ("keyColours", themeKeys);
    whiteKeys = p.getColour ("whiteKeys", whiteKeys);
    blackKeys = p.getColour ("blackKeys", blackKeys);
}

KeyboardLayer::Light KeyboardLayer::getLight (int note, const FrameContext& frame) const noexcept
{
    const auto& key = frame.keyboard.getKey (note);

    if (key.pressCount == 0)
        return {};

    const float strength = 0.35f + 0.65f * key.velocity;

    const auto& noteColour = colourSource == customColour ? lightColour : frame.noteColours[static_cast<size_t> (note)];

    using PedalDisplay = RenderSettings::PedalDisplay;
    const auto pedal = frame.settings.pedal;

    if (key.down || (key.sustained && pedal == PedalDisplay::held))
        return { strength, noteColour };

    if (key.sustained && pedal == PedalDisplay::lines)
        return { strength * sustainedLevel, frame.settings.theme.sustained };

    // Short fade-out after the note stops sounding, in the colour it had last.
    // With the pedal display off, the fade starts when the finger lifts.
    const auto endTime = (pedal == PedalDisplay::off && ! key.down) ? key.releaseTime : key.endTime;
    const auto u = (frame.time - endTime) / (double) juce::jmax (0.01f, releaseFade);

    if (u >= 1.0)
        return {};

    // Linear by default; eased: a smoothstep, so the light leaves and lands softly.
    auto fade = 1.0 - u;

    if (releaseEasing && u > 0.0)
        fade = 1.0 - u * u * (3.0 - 2.0 * u);

    const bool endedByPedal = key.endTime > key.releaseTime + 1.0e-6;

    if (endedByPedal && pedal == PedalDisplay::lines)
        return { strength * sustainedLevel * (float) juce::jmin (1.0, fade), frame.settings.theme.sustained };

    return { strength * (float) juce::jmin (1.0, fade), noteColour };
}

void KeyboardLayer::render (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    auto& quads = frame.quads;
    const auto area = layout.getBounds();

    if (area.isEmpty())
        return;

    const float px = juce::jmax (1.0f, std::round (frame.scale));
    const float glowPixels = glowHeightLogical * frame.scale * glowHeight;
    const int lo = layout.getLowestNote(), hi = layout.getHighestNote();
    const auto& theme = frame.settings.theme;

    const bool custom = keyColours == customKeys;
    const auto whiteTop = custom ? whiteKeys : theme.whiteKeyTop, whiteBottom = custom ? darker (whiteKeys, 0.86f) : theme.whiteKeyBottom;
    const auto blackTop = custom ? blackKeys : theme.blackKeyTop, blackBottom = custom ? darker (blackKeys, 0.7f) : theme.blackKeyBottom;
    const float keyLight = lightKeys ? lightStrength : 0.0f;

    quads.addRect (area, theme.keyBed);

    // Glow above lit keys.
    for (int n = lo; glow && glowStrength > 0.0f && n <= hi; ++n)
    {
        const auto light = getLight (n, frame);

        if (light.amount <= 0.0f)
            continue;

        const auto key = layout.getKeyBounds (n);
        const auto glowArea = juce::Rectangle<float> (key.getX(), area.getY() - glowPixels * light.amount,
                                                      key.getWidth(), glowPixels * light.amount);
        quads.addVerticalGradient (glowArea, light.colour.withAlpha (0.0f),
                                   light.colour.withAlpha (juce::jmin (1.0f, 0.5f * light.amount * glowStrength)));
    }

    // White keys.
    for (int n = lo; n <= hi; ++n)
    {
        if (KeyboardLayout::isBlackKey (n))
            continue;

        const auto key = layout.getKeyBounds (n).withTrimmedRight (px);
        const auto light = keyLight > 0.0f ? getLight (n, frame) : Light {};
        const float amount = juce::jmin (1.0f, light.amount * keyLight);

        auto top = whiteTop, bottom = whiteBottom;

        if (amount > 0.0f)
        {
            top = top.interpolatedWith (light.colour, amount);
            bottom = bottom.interpolatedWith (light.colour, amount * 0.75f);
        }

        quads.addVerticalGradient (key, top, bottom);
    }

    // Black keys on top.
    for (int n = lo; n <= hi; ++n)
    {
        if (! KeyboardLayout::isBlackKey (n))
            continue;

        const auto key = layout.getKeyBounds (n);
        const auto light = keyLight > 0.0f ? getLight (n, frame) : Light {};
        const float amount = juce::jmin (1.0f, light.amount * keyLight);

        auto top = blackTop, bottom = blackBottom;

        if (amount > 0.0f)
        {
            top = top.interpolatedWith (light.colour, amount * 0.8f);
            bottom = bottom.interpolatedWith (light.colour, amount);
        }

        quads.addVerticalGradient (key, top, bottom);
    }

    // Rail along the top edge of the keys.
    quads.addRect ({ area.getX(), area.getY(), area.getWidth(), 3.0f * px }, theme.rail);
}
} // namespace glitter::render
