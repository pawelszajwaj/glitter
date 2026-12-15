#pragma once

#include "RenderLayer.h"
#include "QuadBatch.h"
#include "ParticleSystem.h"

#include <array>
#include <cstdint>
#include <vector>

namespace glitter::render
{
/** Sparks (B-002).

    - On every strike, a burst of sparks leaves the top of the key: count, speed and
      brightness from velocity. They fly up in a fan, slow down in the air and fall back.
    - While a key is held (or pedal-sustained, more faintly) it sheds a slow trickle of
      small embers that float upwards. Emission is a rate per second, not per frame.

    Each spark is drawn as a soft streak stretched along its motion, white-hot at first and
    cooling to the note colour (Theme: hot -> note colour; embers of pedal-held notes use
    the sustained colour). Additive blending, own shader, fixed pool
    (ParticleSystem::capacity) and a vertex buffer sized once: no per-frame allocation.

    Layer type "particles" (V-001). Parameters (multipliers; defaults = the original look):
      bursts   0–4, sparks per strike        embers   0–4, embers per second while held
      speed    0.1–3, spark launch speed     spread   0.1–3, width of the spark fan
      gravity  -2–3, negative = sparks float up    size  0.2–4, spark and ember size
      flare    on/off, the short flash where the key meets the trail
*/
class ParticleLayer final : public RenderLayer
{
public:
    ParticleLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;

    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    struct Vertex
    {
        float x, y;      // pixels
        float u, v;      // -1..1 across / along the streak
        float r, g, b, a;
    };

    float burstScale = 1.0f, emberScale = 1.0f, speedScale = 1.0f, spreadScale = 1.0f;
    float gravityScale = 1.0f, sizeScale = 1.0f;
    bool drawFlare = true;

    ParticleSystem particles;
    juce::Random random;
    std::array<std::uint32_t, 128> seenPressCount {};
    std::array<float, 128> emberDebt {};    // fractional embers owed per key
    std::vector<Vertex> vertices;           // reserved once for the whole pool

    std::unique_ptr<juce::OpenGLShaderProgram> shader;
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> viewSizeUniform;
    juce::uint32 vao = 0, vbo = 0;

    void emit (const FrameContext& frame);
    void burst (int note, float velocity, const FrameContext& frame);
    void ember (int note, float velocity, bool sustained, const FrameContext& frame);
    void buildVertices (const FrameContext& frame);
    void draw (const FrameContext& frame);

    float rand (float lo, float hi) noexcept { return lo + (hi - lo) * random.nextFloat(); }
};
} // namespace glitter::render
