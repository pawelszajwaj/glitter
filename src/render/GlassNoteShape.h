#pragma once

#include "NoteTrailTracker.h"
#include "RenderSettings.h"

namespace glitter::render
{
/** Where and how bright one glass note is this frame (V-010). Logic only (no GL), unit-tested.

    A note is a pill standing on its key: its top is the moment of the strike, rising at the
    note speed; its bottom stays on the key while the note sounds, then lets go and drifts up.
    Same timing and easing curves as the eased trails (V-007), so the two layers match:
      grow-in:  smoothstep (age / growTime) on brightness, width from 30 % to full
      fade-out: (1 - u)^2, u = time since the note let go of the key / fadeTime
    A pill is never shorter than it is wide, so a short note is an almost square pill and a
    long note a tall capsule.

    Pedal (RenderSettings::PedalDisplay), for the part held by the pedal after the finger
    lifted: off = the note lets go at the finger release; held = one pill, the pedal-held part
    drawn dimmer (pedalFrom .. bottom); lines = the pill ends at the finger release and a
    thinner, dimmer stem pill goes on below it.

    V-018 options: noFade keeps a released note at full brightness while it rises (the layer's
    top fade zone still fades it as it leaves the screen); velocitySize / velocityBrightness
    scale how much velocity changes the width / brightness (0 = every note as if struck at full
    velocity).
*/
struct GlassPill
{
    bool visible = false;
    float top = 0.0f, bottom = 0.0f;   // y, physical pixels (top < bottom)
    float pedalFrom = 0.0f;            // held: the part below this y is pedal-held (== bottom if none)
    float width = 0.0f;
    float brightness = 0.0f;           // 0–1: velocity × grow-in × fade-out

    bool hasStem = false;              // lines: the pedal-held stem
    float stemTop = 0.0f, stemBottom = 0.0f, stemWidth = 0.0f;
};

struct GlassNoteShape
{
    struct Params
    {
        float width = 0.7f;        // fraction of the key width (velocity changes it ±15 %)
        float growTime = 0.08f;    // seconds; 0 = appear at once
        float fadeTime = 1.2f;     // seconds, after the note lets go of the key
        RenderSettings::PedalDisplay pedal = RenderSettings::PedalDisplay::held;
        bool noFade = false;             // V-018: no fade-out after letting go (only the top zone fades)
        float velocitySize = 1.0f;       // V-018: how much velocity changes the width (0 = all alike)
        float velocityBrightness = 1.0f; // V-018: how much velocity changes brightness (0 = all full)
    };

    struct Geometry
    {
        float keyTop = 0.0f;            // y where notes stand on the keys
        float pixelsPerSecond = 1.0f;   // rise speed
        double now = 0.0;
        float keyWidth = 0.0f;          // the note's base width (Params::width is a fraction of it)
    };

    /** V-018: a setup's own choice for the pedal-held part ("pedal" param); app = follow
        RenderSettings::pedal. full = held, but drawn as bright as a held key. */
    enum class PedalMode { app, held, full, lines, off };

    struct PedalLook
    {
        RenderSettings::PedalDisplay display;
        float dim;   // brightness of the pedal-held part (held / full)
    };

    static constexpr float heldPedalDim = 0.6f;

    static PedalLook resolvePedal (PedalMode, RenderSettings::PedalDisplay appSetting) noexcept;

    static constexpr float minVelocityWidth = 0.85f;   // width × 0.85 at velocity 0, × 1.15 at 1
    static constexpr float velocityWidthSpan = 0.30f;
    static constexpr float minBrightness = 0.45f;      // at velocity 0
    static constexpr float growStartWidth = 0.30f;
    static constexpr float stemWidthRatio = 0.45f;     // lines: stem width relative to the pill

    static GlassPill compute (const NoteTrail&, const Params&, const Geometry&) noexcept;

    static float smoothstep (float t) noexcept;

    /** Velocity as felt by a property: 1 - amount * (1 - velocity), so amount 0 = full velocity. */
    static float effectiveVelocity (float velocity, float amount) noexcept;

    /** When a trail can be dropped: it has risen off the view or (fadeTime, unless noFade) faded out. */
    static double removeBefore (const Params&, const Geometry&, float margin) noexcept;
};
} // namespace glitter::render
