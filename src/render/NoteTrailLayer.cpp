#include "NoteTrailLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"

#include <cmath>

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
constexpr float growStartWidth = 0.30f;     // easing: a new bar starts at this part of its width

float smoothstep (float t) noexcept
{
    t = juce::jlimit (0.0f, 1.0f, t);
    return t * t * (3.0f - 2.0f * t);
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
             ParamSpec::number ("fadeZone", "Fade zone", 0.40f, 0.0f, 1.0f),
             ParamSpec::toggle ("easing", "Ease in and out", false),
             ParamSpec::number ("growTime", "Grow-in time (s)", 0.08f, 0.0f, 0.5f),
             ParamSpec::number ("fadeTime", "Fade-out time (s)", 1.2f, 0.2f, 4.0f),
             ParamSpec::toggle ("roundedEnds", "Rounded ends", false) };
}

void NoteTrailLayer::applyParams (const LayerParams& p)
{
    widthScale = p.getNumber ("width", 1.0f);
    brightnessScale = p.getNumber ("brightness", 1.0f);
    haloScale = p.getNumber ("halo", 1.0f);
    drawHead = p.getToggle ("head", true);
    fadeZone = p.getNumber ("fadeZone", 0.40f);
    easing = p.getToggle ("easing", false);
    growTime = p.getNumber ("growTime", 0.08f);
    fadeTime = p.getNumber ("fadeTime", 1.2f);
    roundedEnds = p.getToggle ("roundedEnds", false);
}

void NoteTrailLayer::render (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto area = layout.getBounds();

    tracker.update (frame.keyboard, layout.getLowestNote(), layout.getHighestNote());

    if (area.isEmpty() || area.getY() <= 0.0f)
        return;

    Geometry g { area.getY(),
                 juce::jmax (1.0f, frame.settings.noteSpeed * frame.scale),
                 area.getY() * fadeZone,
                 frame.scale,
                 frame.time,
                 easing,
                 {},
                 0 };

    // Quads are split where the fade-out towards the top changes slope, so the blend stays
    // exact: at fadeStart for the linear fade; at the top and smoothFadeSteps points in the
    // zone for the smooth one.
    if (g.smoothFade)
        for (int i = 0; i <= smoothFadeSteps; ++i)
            g.fadeStops[static_cast<size_t> (g.numFadeStops++)] = g.fadeStart * (float) i / (float) smoothFadeSteps;
    else
        g.fadeStops[static_cast<size_t> (g.numFadeStops++)] = g.fadeStart;

    // A trail is gone once its bottom has risen past the top of the view, or (easing) once it
    // has faded out. The fade starts when the bar lets go of the key, which is never before
    // the trail's end time with the pedal display on, and before it with it off.
    const auto margin = 4.0f * g.scale;
    auto removeBefore = frame.time - (double) ((g.keyTop + margin) / g.pixelsPerSecond);

    if (easing)
        removeBefore = juce::jmax (removeBefore, frame.time - (double) fadeTime);

    tracker.removeEndedBefore (removeBefore);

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
    const bool letGoAtRelease = pedal == PedalDisplay::off && trail.released;
    const auto bottom = letGoAtRelease ? yAt (trail.release)
                      : trail.ended    ? yAt (trail.end)
                                       : g.keyTop;

    if (bottom < 0.0f)
        return;

    // Easing: grow in at the strike, fade out (ease-out) once the bar has let go of the key.
    float fade = 1.0f, grow = 1.0f;

    if (easing)
    {
        if (growTime > 0.0f)
            grow = smoothstep ((float) ((g.now - trail.start) / (double) growTime));

        if (letGoAtRelease || trail.ended)
        {
            const auto letGo = letGoAtRelease ? trail.release : trail.end;
            const auto u = juce::jlimit (0.0f, 1.0f, (float) ((g.now - letGo) / (double) fadeTime));
            fade = (1.0f - u) * (1.0f - u);
        }

        fade *= grow;

        if (fade <= 0.0f)
            return;
    }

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
    const auto widthGrow = growStartWidth + (1.0f - growStartWidth) * grow;
    const auto width = keyWidth * (minWidthRatio + (1.0f - minWidthRatio) * trail.velocity) * widthScale * widthGrow;
    const auto brightness = (minBrightness + (1.0f - minBrightness) * trail.velocity) * brightnessScale * fade;
    const auto cx = key.getCentreX();
    auto& quads = frame.quads;
    const auto& theme = frame.settings.theme;
    const auto& held = frame.noteColours[static_cast<size_t> (trail.note)];
    const bool hasStem = bottom > releaseY;

    // PedalDisplay::lines: pedal-held stem, from the finger release down to where the sound ended.
    if (hasStem)
    {
        const auto stem = theme.sustained.withAlpha (brightness * stemBrightness);
        const auto stemWidth = juce::jmax (2.0f * g.scale, width * stemWidthRatio);

        if (roundedEnds)
            drawRoundedBar (quads, g, cx, stemWidth, releaseY, bottom,
                            stem.withMultipliedAlpha (0.5f), stem, 0.6f * haloScale, false, true);
        else
            drawBar (quads, g, cx, stemWidth, releaseY, bottom,
                     stem.withMultipliedAlpha (0.5f), stem, 0.6f * haloScale);
    }

    // The note: from the strike down to the finger release (or where the sound ended).
    if (releaseY > top)
    {
        const auto edge = held.withAlpha (0.55f * brightness);
        const auto centre = held.interpolatedWith (theme.hot, 0.55f * trail.velocity).withAlpha (0.95f * brightness);

        if (roundedEnds)
            drawRoundedBar (quads, g, cx, width, top, releaseY, edge, centre, haloScale, true, ! hasStem);
        else
            drawBar (quads, g, cx, width, top, releaseY, edge, centre, haloScale);

        if (! drawHead)
            return;

        // Bright leading edge: the moment the key was struck.
        const auto headHeight = juce::jmin (releaseY - top, headHeightLogical * g.scale);
        const auto head = theme.hot.withAlpha (0.8f * brightness);

        if (roundedEnds)
        {
            const Caps caps { top, releaseY, juce::jmin (width * 0.5f, (releaseY - top) * 0.5f), 0.0f };
            drawHeadAt (quads, g, cx, width, top, headHeight, head, &caps);
        }
        else
        {
            drawHeadAt (quads, g, cx, width, top, headHeight, head, nullptr);
        }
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

float NoteTrailLayer::Caps::capScale (float y) const noexcept
{
    const auto circle = [] (float d) { return std::sqrt (juce::jmax (0.0f, 1.0f - d * d)); };

    if (topRadius > 0.0f && y < top + topRadius)
        return circle ((top + topRadius - y) / topRadius);

    if (bottomRadius > 0.0f && y > bottom - bottomRadius)
        return circle ((y - (bottom - bottomRadius)) / bottomRadius);

    return 1.0f;
}

int NoteTrailLayer::numCapSlices (float radius, float scale) noexcept
{
    // About one slice per logical pixel of the radius: smooth enough, few quads.
    return juce::jlimit (2, 12, (int) std::ceil (radius / juce::jmax (1.0f, scale)));
}

void NoteTrailLayer::drawRoundedBar (QuadBatch& quads, const Geometry& g, float cx, float width, float top, float bottom,
                                     Rgba edge, Rgba centre, float haloAmount, bool roundTop, bool roundBottom)
{
    const auto length = bottom - top;
    const auto maxRadius = juce::jmin (width * 0.5f, length * 0.5f);

    // While a bar stands on its key its bottom stays square; the cap rounds over as it rises
    // away from the key (radius = distance risen), so the shape never changes in one frame.
    const Caps caps { top, bottom,
                      roundTop ? maxRadius : 0.0f,
                      roundBottom ? juce::jlimit (0.0f, maxRadius, g.keyTop - bottom) : 0.0f };

    const auto drawCap = [&] (float from, float to)
    {
        const int n = numCapSlices (to - from, g.scale);

        for (int i = 0; i < n; ++i)
        {
            const auto y1 = from + (to - from) * (float) i / (float) n;
            const auto y2 = from + (to - from) * (float) (i + 1) / (float) n;
            drawBar (quads, g, cx, width * caps.capScale (0.5f * (y1 + y2)), y1, y2, edge, centre, haloAmount);
        }
    };

    const auto bodyTop = top + caps.topRadius, bodyBottom = bottom - caps.bottomRadius;

    if (caps.topRadius > 0.0f)
        drawCap (top, bodyTop);

    if (bodyBottom > bodyTop)
        drawBar (quads, g, cx, width, bodyTop, bodyBottom, edge, centre, haloAmount);

    if (caps.bottomRadius > 0.0f)
        drawCap (bodyBottom, bottom);
}

void NoteTrailLayer::drawHeadAt (QuadBatch& quads, const Geometry& g, float cx, float width, float top, float height,
                                 Rgba head, const Caps* caps)
{
    if (height <= 0.0f)
        return;

    if (caps == nullptr || caps->topRadius <= 0.0f)
    {
        addFaded (quads, g, { cx - width * 0.5f, top, width, height },
                  head, head, head.withAlpha (0.0f), head.withAlpha (0.0f));
        return;
    }

    // Rounded: the head follows the cap's outline, slice by slice.
    const int n = numCapSlices (height, g.scale);

    for (int i = 0; i < n; ++i)
    {
        const auto t1 = (float) i / (float) n, t2 = (float) (i + 1) / (float) n;
        const auto y1 = top + height * t1, y2 = top + height * t2;
        const auto w = width * caps->capScale (0.5f * (y1 + y2));
        const auto c1 = scaled (head, 1.0f - t1), c2 = scaled (head, 1.0f - t2);
        addFaded (quads, g, { cx - w * 0.5f, y1, w, y2 - y1 }, c1, c1, c2, c2);
    }
}

void NoteTrailLayer::addFaded (QuadBatch& quads, const Geometry& g, juce::Rectangle<float> r, Rgba left, Rgba right)
{
    addFaded (quads, g, r, left, right, left, right);
}

void NoteTrailLayer::addFaded (QuadBatch& quads, const Geometry& g, juce::Rectangle<float> r,
                               Rgba tl, Rgba tr, Rgba bl, Rgba br)
{
    // Fade out towards the top of the view. Without easing the fade is linear above fadeStart
    // (down to minAlphaAtTop) and flat below it; with easing it is a smoothstep from 0 at the
    // top. Colours are blended linearly across a quad, so a quad is split at every fade stop
    // it crosses to keep the curve.
    const auto alphaAt = [&g] (float y)
    {
        if (y >= g.fadeStart)
            return 1.0f;

        const auto t = juce::jlimit (0.0f, 1.0f, y / g.fadeStart);
        return g.smoothFade ? smoothstep (t) : minAlphaAtTop + (1.0f - minAlphaAtTop) * t;
    };

    const auto x = r.getX(), w = r.getWidth(), y1 = r.getY(), y2 = r.getBottom();

    const auto add = [&] (float top, float bottom, Rgba l1, Rgba r1, Rgba l2, Rgba r2)
    {
        const auto a1 = alphaAt (top), a2 = alphaAt (bottom);

        if (a1 <= 0.0f && a2 <= 0.0f)
            return;

        quads.addQuad ({ x, top, w, bottom - top }, scaled (l1, a1), scaled (r1, a1), scaled (l2, a2), scaled (r2, a2));
    };

    auto segTop = y1;
    auto segL = tl, segR = tr;

    for (int i = 0; i < g.numFadeStops; ++i)
    {
        const auto stop = g.fadeStops[static_cast<size_t> (i)];

        if (stop <= segTop || stop >= y2)
            continue;

        const auto t = (stop - y1) / (y2 - y1);
        const auto ml = tl.interpolatedWith (bl, t), mr = tr.interpolatedWith (br, t);
        add (segTop, stop, segL, segR, ml, mr);
        segTop = stop;
        segL = ml;
        segR = mr;
    }

    add (segTop, y2, segL, segR, bl, br);
}
} // namespace glitter::render
