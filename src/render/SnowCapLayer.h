#pragma once

#include "RenderLayer.h"
#include "SnowCover.h"
#include "SpriteBatch.h"
#include "WeatherInput.h"

#include <array>

namespace glitter::render
{
/** Snow lying on the keys (V-004), an overlay layer (drawn over the keyboard). A thin white
    layer builds up on every key, thicker on some than others, with a few glints. It melts off
    keys while they sound (pedal-aware) and a strike shakes part of it up into a puff of
    powder. Uses SnowCover for the depth per key.

    Layer type "snowCap" (use with "overlay": true). Parameters:
      settle    0–3   how fast snow builds up;  melt 0–3 how fast it melts off sounding keys
      thickness 0.02–0.5  full depth, as a fraction of the white key length
      start     0–1   how much snow there is when the setup starts
      puffs     on/off powder thrown up on strikes;  glints 0–2 sparkle
      colour          snow colour
*/
class SnowCapLayer final : public RenderLayer
{
public:
    SnowCapLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    static constexpr int maxPowder = 900;

    struct Powder { float x, y, vx, vy, age, life, size; };

    float settle = 1.0f, melt = 1.0f, thickness = 0.16f, start = 0.7f, glints = 1.0f;
    bool puffs = true;
    Rgba colour;

    SnowCover cover;
    bool filled = false;
    std::array<Powder, maxPowder> powder {};
    int numPowder = 0;

    WeatherInput input;
    SpriteBatch sprites { maxPowder + 128 * 6 + 8 };
    juce::Random random;

    float rand (float lo, float hi) noexcept { return lo + (hi - lo) * random.nextFloat(); }
};
} // namespace glitter::render
