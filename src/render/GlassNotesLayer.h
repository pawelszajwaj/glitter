#pragma once

#include "GlassNoteShape.h"
#include "NoteTrailTracker.h"
#include "RenderLayer.h"
#include "StrikeColours.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace glitter::render
{
/** Rising notes as small rounded glass pills (V-010, calm look).

    Every strike is a pill standing on its key, rising like the trails (same timing, same eased
    grow-in and fade-out as V-007 trails with easing on). Each pill is drawn by one shader from
    a signed distance to a rounded rectangle: a bright thin rim, a dim see-through middle and a
    small soft halo, all in the note's colour. The colour never runs to white: where a pill is
    brighter than full, the whole colour is scaled down so it keeps its hue.

    - Colour: the note's colour at its strike (`frame.noteColours`), kept per note in
      StrikeColours, so re-striking a key does not recolour its older notes still rising.
    - Velocity changes width (±15 %) and brightness, never colour.
    - Short notes are almost square pills, long notes tall capsules (never shorter than wide).
    - Pedal-held part (RenderSettings::pedal): off = lets go at the finger release; held = the
      same pill, the pedal-held part dimmer; lines = a thinner, dimmer stem pill below.
    - Facets: fake bevel, a lighter top face, darker sides and a soft highlight that slides
      across the note as it rises. No 3D geometry.

    Additive; fixed-size storage (trail pool, colour memory, vertex buffer reserved once).

    Layer type "glassNotes". Parameters:
      width     0.3–1.2 (0.7)   pill width, fraction of the key width
      corner    0–1 (0.35)      corner radius as a fraction of the width (0.5+ = full capsule)
      rim       0–3 (1)         rim brightness
      rimWidth  0.5–4 px (1.5)  rim thickness (logical pixels)
      fill      0–1 (0.3)       brightness of the see-through middle
      halo      0–3 (0.6)       halo size (1 ≈ 7 px); 0 = none
      facets    (off)           cut-gem look
      react     0–2 (0)         follows FrameContext::loudness: rim and halo a little brighter
                                in loud passages, a little dimmer in quiet ones (0 = steady)
      fadeZone  0–1 (0.4)       part of the space above the keys (from the top) where notes fade
      growTime  0–0.5 s (0.08)  grow-in at the strike
      fadeTime  0.2–4 s (1.2)   fade-out after the note lets go of the key
      noFade    (off)           V-018: a released note stays at full brightness while it rises;
                                only the top fade zone fades it as it leaves the screen
      pedal     app / held / full / lines / off (app)
                                V-018: the pedal-held part. app = RenderSettings::pedal;
                                held = 60 %; full = like a held key; lines = dim stem;
                                off = the note lets go at the finger release
      velocitySize        0–1 (1)  V-018: how much velocity changes the width (0 = all alike)
      velocityBrightness  0–1 (1)  V-018: how much velocity changes brightness (0 = all full)
*/
class GlassNotesLayer final : public RenderLayer
{
public:
    GlassNotesLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    float width = 0.7f, corner = 0.35f, rim = 1.0f, rimWidth = 1.5f, fill = 0.3f, halo = 0.6f,
          react = 0.0f, fadeZone = 0.4f, growTime = 0.08f, fadeTime = 1.2f;
    bool facets = false, noFade = false;
    float velocitySize = 1.0f, velocityBrightness = 1.0f;
    GlassNoteShape::PedalMode pedalMode = GlassNoteShape::PedalMode::app;

    struct Vertex
    {
        float x, y;            // screen, physical pixels
        float lx, ly;          // offset from the pill's centre
        float hx, hy;          // pill half size
        float r, g, b, a;      // colour; a = brightness
        float radius, rimWidth, haloSize, pedalFrom;   // pedalFrom: local y below which it is dimmed
        float rim, fill, halo, facets;                 // levels
        float band, pedalDim;                          // facets: highlight position (local); pedal-part brightness
    };

    struct Pill
    {
        float cx, top, bottom, width;
        Rgba colour;           // a = brightness
        float pedalFrom;       // y; >= bottom when there is no pedal-held part
        float pedalDim;
        float band;
    };

    static constexpr int maxPills = NoteTrailTracker::capacity * 2;   // + a stem each

    NoteTrailTracker tracker;
    std::unique_ptr<StrikeColours> colours = std::make_unique<StrikeColours>();   // ~100 KB: heap, once
    std::array<std::uint32_t, 128> seenPressCount {};
    std::vector<Vertex> vertices;

    std::unique_ptr<juce::OpenGLShaderProgram> shader;
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> viewSizeUniform, fadeStartUniform;
    juce::uint32 vao = 0, vbo = 0;

    void recordStrikes (const FrameContext&);
    void addPill (const Pill&, float scale, float rimLevel, float haloLevel);
    void flush (const FrameContext&, float fadeStart);
};
} // namespace glitter::render
