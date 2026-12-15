#include "NoteTrailLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"

namespace glitter::render
{
using namespace juce::gl;

namespace
{
constexpr float minWidthRatio = 0.50f;      // of the key width, at velocity 0
constexpr float minBrightness = 0.40f;      // at velocity 0
constexpr float stemWidthRatio = 0.45f;     // PedalDisplay::lines: pedal-held part, relative to the bar
constexpr float stemBrightness = 0.55f;
constexpr float minAlphaAtTop = 0.15f;
constexpr float headHeightLogical = 7.0f;   // bright leading edge at the top of a bar
constexpr float minLengthLogical = 2.0f;

float alphaAt (const float y, const float fadeStart) noexcept
{
    if (y >= fadeStart)
        return 1.0f;

    const auto t = juce::jlimit (0.0f, 1.0f, y / fadeStart);
    return minAlphaAtTop + (1.0f - minAlphaAtTop) * t;
}

Rgba scaled (Rgba c, float alpha) noexcept
{
    return c.withAlpha (c.a * alpha);
}

const LayerRegistration registration { LayerType::of<NoteTrailLayer> ("trails", "Note trails") };
} // namespace

ParamSpecs NoteTrailLayer::getParamSpecs()
{
    return { ParamSpec::number ("width", "Width", 1.0f, 0.1f, 3.0f),
             ParamSpec::number ("brightness", "Brightness", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("halo", "Halo", 1.0f, 0.0f, 4.0f),
             ParamSpec::toggle ("head", "Bright head", true),
             ParamSpec::number ("fadeZone", "Fade zone", 0.40f, 0.0f, 1.0f) };
}

void NoteTrailLayer::applyParams (const LayerParams& p)
{
    widthScale = p.getNumber ("width", 1.0f);
    brightnessScale = p.getNumber ("brightness", 1.0f);
    haloScale = p.getNumber ("halo", 1.0f);
    drawHead = p.getToggle ("head", true);
    fadeZone = p.getNumber ("fadeZone", 0.40f);
}

void NoteTrailLayer::render (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto area = layout.getBounds();

    tracker.update (frame.keyboard, layout.getLowestNote(), layout.getHighestNote());

    if (area.isEmpty() || area.getY() <= 0.0f)
        return;

    const Geometry g { area.getY(),
                       juce::jmax (1.0f, frame.settings.noteSpeed * frame.scale),
                       area.getY() * fadeZone,
                       frame.scale,
                       frame.time };

    // A trail is gone once its bottom has risen past the top of the view.
    const auto margin = 4.0f * g.scale;
    tracker.removeEndedBefore (frame.time - (double) ((g.keyTop + margin) / g.pixelsPerSecond));

    glBlendFunc (GL_SRC_ALPHA, GL_ONE);   // additive: overlapping light adds up

    for (const auto& trail : tracker)
        drawTrail (trail, frame, g);
}

void NoteTrailLayer::drawTrail (const NoteTrail& trail, const FrameContext& frame, const Geometry& g)
{
    const auto& layout = frame.layout;
    const auto key = layout.getKeyBounds (trail.note);

    if (key.isEmpty())
        return;

    const auto yAt = [&g] (double t)
    {
        return g.keyTop - (float) juce::jmax (0.0, g.now - t) * g.pixelsPerSecond;
    };

    using PedalDisplay = RenderSettings::PedalDisplay;
    const auto pedal = frame.settings.pedal;

    // With the pedal display off, a note ends visually when the finger lifts.
    const auto bottom = (pedal == PedalDisplay::off && trail.released) ? yAt (trail.release)
                      : trail.ended                                    ? yAt (trail.end)
                                                                       : g.keyTop;

    if (bottom < 0.0f)
        return;

    auto top = yAt (trail.start);
    const auto minLength = minLengthLogical * g.scale;
    top = juce::jmin (top, bottom - minLength);
    // held: a pedal-held note is one solid bar until the sound ends.
    // lines: the solid bar ends at the finger release; a stem goes on below it.
    const auto releaseY = (pedal == PedalDisplay::lines && trail.released)
                              ? juce::jlimit (top, bottom, yAt (trail.release))
                              : bottom;

    const bool black = KeyboardLayout::isBlackKey (trail.note);
    const auto keyWidth = black ? key.getWidth() : layout.getWhiteKeyWidth() * 0.82f;
    const auto width = keyWidth * (minWidthRatio + (1.0f - minWidthRatio) * trail.velocity) * widthScale;
    const auto brightness = (minBrightness + (1.0f - minBrightness) * trail.velocity) * brightnessScale;
    const auto cx = key.getCentreX();
    auto& quads = frame.quads;
    const auto& theme = frame.settings.theme;
    const auto& held = frame.noteColours[static_cast<size_t> (trail.note)];

    // PedalDisplay::lines: pedal-held stem, from the finger release down to where the sound ended.
    if (bottom > releaseY)
    {
        const auto stem = theme.sustained.withAlpha (brightness * stemBrightness);
        drawBar (quads, g, cx, juce::jmax (2.0f * g.scale, width * stemWidthRatio), releaseY, bottom,
                 stem.withMultipliedAlpha (0.5f), stem, 0.6f * haloScale);
    }

    // The note: from the strike down to the finger release (or where the sound ended).
    if (releaseY > top)
    {
        drawBar (quads, g, cx, width, top, releaseY,
                 held.withAlpha (0.55f * brightness),
                 held.interpolatedWith (theme.hot, 0.55f * trail.velocity).withAlpha (0.95f * brightness),
                 haloScale);

        if (! drawHead)
            return;

        // Bright leading edge: the moment the key was struck.
        const auto headHeight = juce::jmin (releaseY - top, headHeightLogical * g.scale);
        const auto head = theme.hot.withAlpha (0.8f * brightness);
        addFaded (quads, g, { cx - width * 0.5f, top, width, headHeight },
                  head, head, head.withAlpha (0.0f), head.withAlpha (0.0f));
    }
}

void NoteTrailLayer::drawBar (QuadBatch& quads, const Geometry& g, float cx, float width, float top, float bottom,
                              Rgba edge, Rgba centre, float haloAmount)
{
    const auto half = width * 0.5f;
    const auto halo = width * 0.65f;
    const auto haloColour = edge.withAlpha (edge.a * 0.35f * haloAmount);
    const auto clear = edge.withAlpha (0.0f);
    const auto h = bottom - top;

    // Soft halo either side, then the body: edge colour at the sides, brighter in the middle.
    addFaded (quads, g, { cx - half - halo, top, halo, h }, clear, haloColour);
    addFaded (quads, g, { cx + half, top, halo, h }, haloColour, clear);
    addFaded (quads, g, { cx - half, top, half, h }, edge, centre);
    addFaded (quads, g, { cx, top, half, h }, centre, edge);
}

void NoteTrailLayer::addFaded (QuadBatch& quads, const Geometry& g, juce::Rectangle<float> r, Rgba left, Rgba right)
{
    addFaded (quads, g, r, left, right, left, right);
}

void NoteTrailLayer::addFaded (QuadBatch& quads, const Geometry& g, juce::Rectangle<float> r,
                               Rgba tl, Rgba tr, Rgba bl, Rgba br)
{
    // Fade out towards the top of the view. The fade is linear above fadeStart and flat
    // below it, so a quad that crosses fadeStart is split there to keep the blend exact.
    const auto x = r.getX(), w = r.getWidth(), y1 = r.getY(), y2 = r.getBottom();

    const auto add = [&] (float top, float bottom, Rgba l1, Rgba r1, Rgba l2, Rgba r2)
    {
        const auto a1 = alphaAt (top, g.fadeStart), a2 = alphaAt (bottom, g.fadeStart);
        quads.addQuad ({ x, top, w, bottom - top }, scaled (l1, a1), scaled (r1, a1), scaled (l2, a2), scaled (r2, a2));
    };

    if (y1 < g.fadeStart && y2 > g.fadeStart)
    {
        const auto t = (g.fadeStart - y1) / (y2 - y1);
        const auto ml = tl.interpolatedWith (bl, t), mr = tr.interpolatedWith (br, t);
        add (y1, g.fadeStart, tl, tr, ml, mr);
        add (g.fadeStart, y2, ml, mr, bl, br);
        return;
    }

    add (y1, y2, tl, tr, bl, br);
}
} // namespace glitter::render
