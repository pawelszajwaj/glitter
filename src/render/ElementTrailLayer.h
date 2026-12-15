#pragma once

#include "RenderLayer.h"
#include "ElementQuadBatch.h"
#include "NoteTrailTracker.h"

namespace glitter::render
{
/** Rising note trails with an element's shape (V-003). Same timing as the "trails" layer
    (a bar grows from the key while held, then lets go and rises), but each trail is one quad
    whose fragment shader draws the shape:

      flame    flickering body that licks upwards, tongues above the strike, hot core
      wave     a ribbon swaying like water, bright rim, rippling light inside
      rock     stacked stone shards with slanted cracks and glowing seams (drawn solid)
      wisp     a few thin strands that curl and lean downwind the higher they rise
      crystal  faceted ice prisms with bright edges and the odd glint
      bolt     a jagged electric line that re-strikes many times a second

    Velocity sets width and brightness. Pedal-held notes follow RenderSettings::pedal
    (off / held / lines: a thin plain stem in the theme's "sustained" colour).

    Layer type "elementTrails". Parameters: shape, width 0.2–3, brightness 0–3,
    motion 0–3 (how much the shape moves: flicker, sway, curl, jaggedness),
    speed 0–3 (animation speed), glow 0–3 (soft light around the shape), lean -3–3 (wisp
    drift, + = right), tint colour + tintAmount 0–1 (blend the note colours towards it),
    edge colour (flame edges / rock body / crystal facets), fadeZone 0–1.
*/
class ElementTrailLayer final : public RenderLayer
{
public:
    enum Shape { flame, wave, rock, wisp, crystal, bolt };

    ElementTrailLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    int shape = flame;
    float widthScale = 1.0f, brightness = 1.0f, motion = 1.0f, speed = 1.0f, glow = 1.0f, lean = 1.0f;
    float fadeZone = 0.4f, tintAmount = 0.0f;
    Rgba tint, edge;

    double clock = 0.0;
    NoteTrailTracker tracker;
    ElementQuadBatch batch { NoteTrailTracker::capacity * 2 };
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> uTime, uShape, uHot, uEdge, uMotion, uGlow, uLean,
        uFadeStart;

    void addTrail (const NoteTrail&, const FrameContext&, float keyTop, float pixelsPerSecond);
    float getSideReach() const noexcept;
    float getCapAbove() const noexcept;
};
} // namespace glitter::render
