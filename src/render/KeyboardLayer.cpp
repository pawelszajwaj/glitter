#include "KeyboardLayer.h"

#include "KeyboardLight.h"
#include "KeyboardLayout.h"
#include "LayerRegistry.h"
#include "core/KeyboardState.h"

#include <cmath>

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
             ParamSpec::colour ("blackKeys", "Black keys (custom)", d.blackKeys),
             ParamSpec::toggle ("rim", "Light line along the keys", d.rim),
             ParamSpec::number ("rimStrength", "Rim strength", d.rimStrength, 0.0f, 2.0f),
             ParamSpec::choice ("rimColour", "Rim colour", { "drift", "theme", "custom" }, d.rimColour),
             ParamSpec::colour ("rimCustomColour", "Rim colour (custom)", d.rimCustomColour),
             ParamSpec::number ("rimReact", "Rim follows the music (0 = steady)", d.rimReact, 0.0f, 2.0f),
             ParamSpec::choice ("keyGlowStyle", "Lit key style", { "paint", "glow" }, d.keyGlowStyle) };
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
    rim = p.getToggle ("rim", false);
    rimStrength = p.getNumber ("rimStrength", 1.0f);
    rimColour = p.getChoice ("rimColour", rimDrift);
    rimCustomColour = p.getColour ("rimCustomColour", rimCustomColour);
    rimReact = p.getNumber ("rimReact", 0.0f);
    keyGlowStyle = p.getChoice ("keyGlowStyle", paintStyle);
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

void KeyboardLayer::gatherLights (const FrameContext& frame) noexcept
{
    numLit = 0;

    for (int n = frame.layout.getLowestNote(); n <= frame.layout.getHighestNote(); ++n)
    {
        auto& light = lights[static_cast<size_t> (n)];
        light = getLight (n, frame);

        if (light.amount > 0.0f)
            litNotes[static_cast<size_t> (numLit++)] = n;
    }
}

void KeyboardLayer::addKeyGlow (QuadBatch& quads, juce::Rectangle<float> key, juce::Rectangle<float> area, float spill,
                                Rgba colour, float topAlpha, float bottomAlpha) const
{
    const auto top = colour.withAlpha (topAlpha), bottom = colour.withAlpha (bottomAlpha);
    quads.addQuad (key, top, top, bottom, bottom);

    // Spill into the neighbours in three eased steps, so no edge shows.
    constexpr int steps = 3;

    for (int i = 0; i < steps; ++i)
    {
        const float t0 = (float) i / steps, t1 = (float) (i + 1) / steps;
        const float inner = KeyboardLight::spillFalloff (t0), outer = KeyboardLight::spillFalloff (t1);
        const auto in0 = colour.withAlpha (topAlpha * inner), out0 = colour.withAlpha (topAlpha * outer);
        const auto in1 = colour.withAlpha (bottomAlpha * inner), out1 = colour.withAlpha (bottomAlpha * outer);

        // Left of the key (inner edge on the right).
        const float l0 = juce::jmax (area.getX(), key.getX() - spill * t1), l1 = key.getX() - spill * t0;

        if (l1 > l0)
            quads.addQuad ({ l0, key.getY(), l1 - l0, key.getHeight() }, out0, in0, out1, in1);

        // Right of the key (inner edge on the left).
        const float r0 = key.getRight() + spill * t0, r1 = juce::jmin (area.getRight(), key.getRight() + spill * t1);

        if (r1 > r0)
            quads.addQuad ({ r0, key.getY(), r1 - r0, key.getHeight() }, in0, out0, in1, out1);
    }
}

void KeyboardLayer::addLightColumns (const FrameContext& frame) const
{
    const auto& layout = frame.layout;
    const auto area = layout.getBounds();
    const float spill = 0.6f * KeyboardLight::spillKeys * layout.getWhiteKeyWidth();
    constexpr float lowerShare = 0.35f;   // the column is brightest in its lower third
    const Rgba none { 0.0f, 0.0f, 0.0f, 1.0f };

    for (int i = 0; i < numLit; ++i)
    {
        const int n = litNotes[static_cast<size_t> (i)];
        const auto& light = lights[static_cast<size_t> (n)];
        const auto key = layout.getKeyBounds (n);
        const float height = glowHeightLogical * 1.4f * frame.scale * glowHeight * (0.6f + 0.4f * light.amount);
        const float base = 0.45f * light.amount * glowStrength;
        const auto colour = KeyboardLight::paleTint (light.colour, 0.6f);
        const auto bright = KeyboardLight::scaled (colour, base), mid = KeyboardLight::scaled (colour, base * 0.35f);

        const float ys[3] = { area.getY() - height, area.getY() - height * lowerShare, area.getY() };
        const Rgba tops[2] = { none, mid }, bottoms[2] = { mid, bright };
        const float xl = juce::jmax (area.getX(), key.getX() - spill), xr = juce::jmin (area.getRight(), key.getRight() + spill);

        // Upper part (nothing â†’ mid), lower part (mid â†’ bright), each with soft sides.
        for (int b = 0; b < 2; ++b)
        {
            const auto t = tops[b], btm = bottoms[b];
            const float y = ys[b], h = ys[b + 1] - ys[b];

            if (key.getX() > xl)
                frame.quads.addQuad ({ xl, y, key.getX() - xl, h }, none, t, none, btm);

            frame.quads.addQuad ({ key.getX(), y, key.getWidth(), h }, t, t, btm, btm);

            if (xr > key.getRight())
                frame.quads.addQuad ({ key.getRight(), y, xr - key.getRight(), h }, t, none, btm, none);
        }
    }
}

Rgba KeyboardLayer::getRimColour (int note, const FrameContext& frame) const noexcept
{
    const auto& theme = frame.settings.theme;

    if (rimColour == rimCustom)
        return rimCustomColour.withAlpha (1.0f);

    if (rimColour == rimTheme && theme.colouring != Theme::NoteColouring::drift)
        return theme.getNoteColour (note, frame.layout.getLowestNote(), frame.layout.getHighestNote()).withAlpha (1.0f);

    return frame.driftColour.withAlpha (1.0f);
}

void KeyboardLayer::addRim (const FrameContext& frame) const
{
    const auto& layout = frame.layout;
    const auto area = layout.getBounds();
    const float unit = KeyboardLight::unitPixels (frame.scale, frame.view.getHeight());
    const float lineHeight = KeyboardLight::rimLineUnits * unit, glowPixels = KeyboardLight::rimGlowUnits * unit;
    const float spread = KeyboardLight::rimSpreadKeys * layout.getWhiteKeyWidth();
    const float level = rimStrength * KeyboardLight::musicFactor (rimReact, frame.loudness);
    const float top = area.getY();
    const Rgba none { 0.0f, 0.0f, 0.0f, 1.0f }, white { 1.0f, 1.0f, 1.0f, 1.0f };
    const bool perKeyColour = rimColour == rimTheme && frame.settings.theme.colouring != Theme::NoteColouring::drift;
    const auto rimColourNow = getRimColour (layout.getLowestNote(), frame);
    const float reach = 3.0f * spread;   // beyond this a lit key adds nothing visible

    // Brightness and colour at x: the rim colour, lifted (and paled a little) above lit keys.
    const auto sample = [&] (float x, int note, Rgba& colour) noexcept
    {
        float boost = 0.0f;

        for (int i = 0; i < numLit; ++i)
        {
            const int n = litNotes[static_cast<size_t> (i)];
            const float dx = x - layout.getKeyCentreX (n);

            if (std::abs (dx) < reach)
                boost += KeyboardLight::rimBoost (dx, spread, lights[static_cast<size_t> (n)].amount);
        }

        boost = KeyboardLight::combineBoosts (boost);
        colour = (perKeyColour ? getRimColour (note, frame) : rimColourNow).interpolatedWith (white, 0.25f * juce::jmin (1.0f, boost));
        return level * (KeyboardLight::rimBase + KeyboardLight::rimLift * boost);
    };

    // Samples at every white key's left edge and centre, quads in between.
    float prevX = area.getX();
    Rgba prevColour;
    float prevLevel = sample (prevX, layout.getLowestNote(), prevColour);

    const auto segment = [&] (float x, int note) noexcept
    {
        Rgba colour;
        const float lvl = sample (x, note, colour);

        if (x > prevX)
        {
            const float w = x - prevX;
            const auto l0 = KeyboardLight::scaled (prevColour, prevLevel), l1 = KeyboardLight::scaled (colour, lvl);
            const auto g0 = KeyboardLight::scaled (prevColour, prevLevel * 0.5f), g1 = KeyboardLight::scaled (colour, lvl * 0.5f);
            const auto d0 = KeyboardLight::scaled (prevColour, prevLevel * 0.3f), d1 = KeyboardLight::scaled (colour, lvl * 0.3f);

            frame.quads.addQuad ({ prevX, top - glowPixels, w, glowPixels }, none, none, g0, g1);        // soft glow above
            frame.quads.addQuad ({ prevX, top, w, lineHeight }, l0, l1, l0, l1);                          // the line
            frame.quads.addQuad ({ prevX, top + lineHeight, w, 2.0f * lineHeight }, d0, d1, none, none);   // a touch below
        }

        prevX = x;
        prevColour = colour;
        prevLevel = lvl;
    };

    for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
    {
        if (KeyboardLayout::isBlackKey (n))
            continue;

        const auto key = layout.getKeyBounds (n);
        segment (key.getX(), n);
        segment (key.getCentreX(), n);
    }

    segment (area.getRight(), layout.getHighestNote());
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
    const bool glowKeys = keyGlowStyle == glowStyle;   // V-012
    const float keyLight = lightKeys ? lightStrength : 0.0f;
    const float paintLight = glowKeys ? 0.0f : keyLight;

    numLit = 0;

    if (rim || glowKeys)
        gatherLights (frame);

    quads.addRect (area, theme.keyBed);

    // Glow above lit keys (paint style; the glow style draws soft light columns at the end).
    for (int n = lo; glow && ! glowKeys && glowStrength > 0.0f && n <= hi; ++n)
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
        const auto light = paintLight > 0.0f ? getLight (n, frame) : Light {};
        const float amount = juce::jmin (1.0f, light.amount * paintLight);

        auto top = whiteTop, bottom = whiteBottom;

        if (amount > 0.0f)
        {
            top = top.interpolatedWith (light.colour, amount);
            bottom = bottom.interpolatedWith (light.colour, amount * 0.75f);
        }

        quads.addVerticalGradient (key, top, bottom);
    }

    // Glow style: pale light on lit white keys, spilling into the white neighbours (the black
    // keys drawn next cover it, as they would cover a real light).
    const float spill = KeyboardLight::spillKeys * layout.getWhiteKeyWidth();

    for (int i = 0; glowKeys && keyLight > 0.0f && i < numLit; ++i)
    {
        const int n = litNotes[static_cast<size_t> (i)];

        if (KeyboardLayout::isBlackKey (n))
            continue;

        const float a = juce::jmin (1.0f, 0.9f * lights[static_cast<size_t> (n)].amount * keyLight);
        addKeyGlow (quads, layout.getKeyBounds (n).withTrimmedRight (px), area, spill,
                    KeyboardLight::paleTint (lights[static_cast<size_t> (n)].colour, 0.45f), a, 0.25f * a);
    }

    // Black keys on top.
    for (int n = lo; n <= hi; ++n)
    {
        if (! KeyboardLayout::isBlackKey (n))
            continue;

        const auto key = layout.getKeyBounds (n);
        const auto light = paintLight > 0.0f ? getLight (n, frame) : Light {};
        const float amount = juce::jmin (1.0f, light.amount * paintLight);

        auto top = blackTop, bottom = blackBottom;

        if (amount > 0.0f)
        {
            top = top.interpolatedWith (light.colour, amount * 0.8f);
            bottom = bottom.interpolatedWith (light.colour, amount);
        }

        quads.addVerticalGradient (key, top, bottom);
    }

    // Glow style: lit black keys, spilling a little over the white keys beside them.
    for (int i = 0; glowKeys && keyLight > 0.0f && i < numLit; ++i)
    {
        const int n = litNotes[static_cast<size_t> (i)];

        if (! KeyboardLayout::isBlackKey (n))
            continue;

        // Brighter and a little more coloured than on white keys: pale light at part strength
        // over a near-black key would read as grey.
        const float a = juce::jmin (1.0f, 1.2f * lights[static_cast<size_t> (n)].amount * keyLight);
        addKeyGlow (quads, layout.getKeyBounds (n), area, 0.6f * spill,
                    KeyboardLight::paleTint (lights[static_cast<size_t> (n)].colour, 0.6f), a, 0.3f * a);
    }

    // Rail along the top edge of the keys.
    quads.addRect ({ area.getX(), area.getY(), area.getWidth(), 3.0f * px }, theme.rail);

    // V-012: light that adds up (the rim line and its glow, light columns over glowing keys).
    const bool columns = glowKeys && glow && glowStrength > 0.0f && numLit > 0;
    const bool rimLine = rim && rimStrength > 0.0f;

    if (! columns && ! rimLine)
        return;

    quads.flush();
    juce::gl::glBlendFunc (juce::gl::GL_SRC_ALPHA, juce::gl::GL_ONE);   // additive; the Renderer flushes the rest next

    if (columns)
        addLightColumns (frame);

    if (rimLine)
        addRim (frame);
}
} // namespace glitter::render
