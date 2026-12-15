#pragma once

#include "RenderLayer.h"
#include "QuadBatch.h"
#include "NoteTrailTracker.h"

namespace glitter::render
{
/** Rising note trails (B-001).

    Every strike becomes a bar standing on its key. While the key is held the bar's bottom
    stays on the key and its top (the moment of the strike) rises, so the bar grows; when the
    note stops sounding the bar lets go of the key and drifts up and off the screen.

    - Width and brightness follow velocity.
    - The part of a note held by the pedal after the finger lifted is drawn as a thinner,
      dimmer stem in the "sustained" colour, under the solid part played with the finger.
    - Position comes straight from timestamps (no per-frame integration), so the motion is
      identical at any frame rate.

    Drawn with additive blending; fixed-size trail pool (NoteTrailTracker), no allocation.
*/
class NoteTrailLayer final : public RenderLayer
{
public:
    struct Colours
    {
        Rgba held      { 0.22f, 0.76f, 1.00f, 1.0f };  // finger on the key
        Rgba core      { 0.86f, 0.97f, 1.00f, 1.0f };  // hot centre line of held notes
        Rgba sustained { 0.64f, 0.40f, 1.00f, 1.0f };  // held by the pedal only
    };

    void render (const FrameContext& frame) override;

    Colours colours;

private:
    struct Geometry
    {
        float keyTop;        // y where trails stand on the keys
        float pixelsPerSecond;
        float fadeStart;     // trails fade out between fadeStart (full) and the top of the view
        float scale;
        double now;
    };

    NoteTrailTracker tracker;

    void drawTrail (const NoteTrail&, const FrameContext&, const Geometry&);
    void drawBar (QuadBatch&, const Geometry&, float centreX, float width, float top, float bottom,
                  Rgba edge, Rgba centre, float haloAmount);
    void addFaded (QuadBatch&, const Geometry&, juce::Rectangle<float>, Rgba left, Rgba right);
    void addFaded (QuadBatch&, const Geometry&, juce::Rectangle<float>, Rgba tl, Rgba tr, Rgba bl, Rgba br);
};
} // namespace glitter::render
