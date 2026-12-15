#pragma once

#include "RenderLayer.h"
#include "ElementQuadBatch.h"

#include <array>
#include <cstdint>

namespace glitter::render
{
/** Animated ambient background for the element setups (V-003), drawn by one full-screen
    fragment shader. Replaces the plain "background" layer.

    Styles:
      heat      dark top, a glow rising from the keys, shimmering heat columns   (fire)
      caustics  deep water, drifting caustic light net, slanting light shafts    (water)
      strata    layered stone bands with grain, warm light from below           (earth)
      wind      soft sky with streaks of air racing sideways                     (air)
      frost     cold gradient, frost crystals creeping in from the edges         (ice)
      storm     rolling clouds that light up from inside on hard strikes        (lightning)

    Playing feeds it: every strike adds "energy" (brighter glow / faster shimmer) that
    decays; in the storm style a hard strike flashes the clouds above the struck key.

    Layer type "elementSky". Parameters: style, colours low / high / accent, brightness 0–3,
    speed 0–3 (animation), scale 0.25–4 (pattern size), react 0–2 (how much playing feeds it).
*/
class ElementSkyLayer final : public RenderLayer
{
public:
    enum Style { heat, caustics, strata, wind, frost, storm };

    ElementSkyLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    int style = heat;
    Rgba low, high, accent;
    float brightness = 1.0f, speed = 1.0f, scale = 1.0f, react = 1.0f;

    double clock = 0.0;
    float energy = 0.0f, flash = 0.0f, flashX = 0.5f;
    std::array<std::uint32_t, 128> seenPressCount {};

    ElementQuadBatch batch { 1 };
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> uTime, uStyle, uLow, uHigh, uAccent, uBrightness,
        uScale, uEnergy, uFlash, uFlashX, uKeyTop, uAspect;

    void listen (const FrameContext& frame);
};
} // namespace glitter::render
