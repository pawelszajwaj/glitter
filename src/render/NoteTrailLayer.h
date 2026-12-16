#pragma once

#include "RenderLayer.h"
#include "QuadBatch.h"
#include "NoteTrailTracker.h"

#include <array>

namespace glitter::render
{
/** Rising note trails (B-001).

    Every strike becomes a bar standing on its key. While the key is held the bar's bottom
    stays on the key and its top (the moment of the strike) rises, so the bar grows; when the
    note stops sounding the bar lets go of the key and drifts up and off the screen.

    - Colour: the note's colour from the Theme, with a hotter centre for harder strikes.
    - Width and brightness follow velocity.
    - A note held by the pedal after the finger lifted follows RenderSettings::pedal:
      off = the bar lets go at the finger release; held = looks exactly like a held key;
      lines = a thinner, dimmer stem in the "sustained" colour under the played part.
    - Position comes straight from timestamps (no per-frame integration), so the motion is
      identical at any frame rate.

    Drawn with additive blending; fixed-size trail pool (NoteTrailTracker), no allocation.

    Layer type "trails" (V-001). Parameters (defaults = the original look):
      width       0.1–3, bar width multiplier
      brightness  0–3, multiplies the bars' alpha
      halo        0–4, the soft glow either side of a bar
      head        on/off, the bright leading edge at the moment of the strike
      fadeZone    0–1, part of the space above the keys (from the top) where trails fade out
      easing      on/off (V-007, default off): a bar grows in over `growTime` at the strike
                  (smoothstep on width and brightness), fades out over `fadeTime` with an
                  ease-out curve once it lets go of the key, and fades smoothly to nothing
                  in the fade zone instead of the linear fade to 15 %
      growTime    0–0.5 s (0.08), with easing
      fadeTime    0.2–4 s (1.2), with easing
      roundedEnds on/off (V-007, default off): round caps instead of square ends and head
*/
class NoteTrailLayer final : public RenderLayer
{
public:
    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void render (const FrameContext& frame) override;

private:
    float widthScale = 1.0f;
    float brightnessScale = 1.0f;
    float haloScale = 1.0f;
    bool drawHead = true;
    float fadeZone = 0.40f;
    bool easing = false;
    float growTime = 0.08f;
    float fadeTime = 1.2f;
    bool roundedEnds = false;

    static constexpr int smoothFadeSteps = 8;   // easing: quads are split this often in the fade zone
    static constexpr int maxFadeStops = smoothFadeSteps + 1;   // + the top of the view

    struct Geometry
    {
        float keyTop;        // y where trails stand on the keys
        float pixelsPerSecond;
        float fadeStart;     // trails fade out between fadeStart (full) and the top of the view
        float scale;
        double now;
        bool smoothFade;     // easing: smoothstep to 0 at the top, else linear to minAlphaAtTop
        std::array<float, maxFadeStops> fadeStops;   // y values where quads are split, ascending
        int numFadeStops;
    };

    /** Where a bar has round caps: its half width at y is scaled by capScale (y). */
    struct Caps
    {
        float top, bottom;
        float topRadius, bottomRadius;   // 0 = square end

        float capScale (float y) const noexcept;
    };

    NoteTrailTracker tracker;

    void drawTrail (const NoteTrail&, const FrameContext&, const Geometry&);
    void drawBar (QuadBatch&, const Geometry&, float centreX, float width, float top, float bottom,
                  Rgba edge, Rgba centre, float haloAmount);
    void drawRoundedBar (QuadBatch&, const Geometry&, float centreX, float width, float top, float bottom,
                         Rgba edge, Rgba centre, float haloAmount, bool roundTop, bool roundBottom);
    void drawHeadAt (QuadBatch&, const Geometry&, float centreX, float width, float top, float height,
                     Rgba head, const Caps*);
    void addFaded (QuadBatch&, const Geometry&, juce::Rectangle<float>, Rgba left, Rgba right);
    void addFaded (QuadBatch&, const Geometry&, juce::Rectangle<float>, Rgba tl, Rgba tr, Rgba bl, Rgba br);

    static int numCapSlices (float radius, float scale) noexcept;
};
} // namespace glitter::render
