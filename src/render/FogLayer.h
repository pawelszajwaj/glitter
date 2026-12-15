#pragma once

#include "RenderLayer.h"
#include "SpriteBatch.h"
#include "WeatherInput.h"

#include <array>

namespace glitter::render
{
/** Fog (V-004): slow layers of mist drifting at different heights and speeds, thickest just
    above the keys. Sounding notes light the mist from inside in their colours and push it
    aside, opening clear pockets above the keys that close again slowly after the notes end.

    Layer type "fog". Put it after the trails so the mist veils them. Parameters:
      density 0–2   how thick the mist is;   height 0.2–1 how high it reaches
      speed   0–3   drift speed;   wind -2–2 drift direction and strength
      colour        mist colour (alpha = thickness)
      light   0–3   how strongly notes light the mist;  push 0–3 how far they clear it
*/
class FogLayer final : public RenderLayer
{
public:
    FogLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    static constexpr int numBands = 3;
    static constexpr int puffsPerBand = 18;
    static constexpr int numPuffs = numBands * puffsPerBand;

    struct Puff { float x, y, size, speed, phase; int band; };

    float density = 1.0f, height = 0.6f, speed = 1.0f, wind = 0.5f, light = 1.0f, push = 1.0f;
    Rgba colour;

    std::array<Puff, numPuffs> puffs {};
    WeatherInput input;
    SpriteBatch sprites { numPuffs * 2 + 140 };
};
} // namespace glitter::render
