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
    cooling to the note colour. Additive blending, own shader, fixed pool
    (ParticleSystem::capacity) and a vertex buffer sized once: no per-frame allocation.
*/
class ParticleLayer final : public RenderLayer
{
public:
    struct Colours
    {
        Rgba spark     { 0.30f, 0.80f, 1.00f, 1.0f };  // note colour sparks cool down to
        Rgba hot       { 1.00f, 0.97f, 0.90f, 1.0f };  // fresh spark
        Rgba sustained { 0.64f, 0.40f, 1.00f, 1.0f };  // embers of pedal-held notes
    };

    ParticleLayer();

    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

    Colours colours;

private:
    struct Vertex
    {
        float x, y;      // pixels
        float u, v;      // -1..1 across / along the streak
        float r, g, b, a;
    };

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
