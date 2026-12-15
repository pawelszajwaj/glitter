#pragma once

#include "RenderLayer.h"
#include "ElementParticles.h"
#include "ElementQuadBatch.h"

#include <array>
#include <cstdint>

namespace glitter::render
{
/** Element sparks (V-003): what flies off a key when it is struck, and what a held key sheds.

    Styles:
      embers   glowing embers rise and flicker, curling on hot air             (fire)
      bubbles  bubbles wobble upwards, a few droplets splash up and fall       (water)
      dust     stone shards tumble up and fall back, dust puffs drift; held
               keys crumble grit                                              (earth)
      gust     light streaks are caught by a gusting wind and carried sideways (air)
      glints   six-pointed ice flakes burst up and flutter down twinkling;
               held keys make glints fall from above                          (ice)
      arcs     fast white-hot sparks crackle out; held keys keep crackling    (lightning)

    Velocity sets how many, how fast, how big and how bright. Held keys (and pedal-held ones,
    per RenderSettings::pedal: off / held / lines = fainter, in the "sustained" colour) keep
    shedding at a rate per second. RenderSettings::particleAmount scales everything.
    Own pool (ElementParticles) and vertex buffer sized once: no per-frame allocation.

    Layer type "elementSparks". Parameters: style, amount 0–4, size 0.2–4, speed 0.1–3,
    gravity -2–3 (multiplies the style's own), wind -3–3 (multiplies the style's own wind;
    negative = to the left), life 0.2–3, held on/off (shed while held), tint colour +
    tintAmount 0–1.
*/
class ElementSparkLayer final : public RenderLayer
{
public:
    enum Style { embers, bubbles, dust, gust, glints, arcs };

    /** Sprite shapes the shader draws. */
    enum Kind : std::uint8_t { streak, bubble, shard, flake, puff };

    ElementSparkLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    int style = embers;
    float amountScale = 1.0f, sizeScale = 1.0f, speedScale = 1.0f, gravityScale = 1.0f, windScale = 1.0f;
    float lifeScale = 1.0f, tintAmount = 0.0f;
    bool shedWhileHeld = true;
    Rgba tint;

    ElementParticles particles;
    juce::Random random;
    std::array<std::uint32_t, 128> seenPressCount {};
    std::array<float, 128> heldDebt {};
    ElementQuadBatch batch { ElementParticles::capacity };
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> uHot;

    void emit (const FrameContext& frame);
    void burst (int note, float velocity, const FrameContext& frame);
    void shed (int note, float velocity, bool faint, const FrameContext& frame);
    void buildQuads (const FrameContext& frame);

    WindField getWind (const FrameContext& frame) const noexcept;
    float getDrag() const noexcept;
    Rgba colourFor (int note, const FrameContext& frame) const noexcept;
    float rand (float lo, float hi) noexcept { return lo + (hi - lo) * random.nextFloat(); }
};
} // namespace glitter::render
