#pragma once

#include "LightningBolt.h"
#include "RenderLayer.h"
#include "SpriteBatch.h"
#include "WeatherInput.h"

#include <array>

namespace glitter::render
{
/** Lightning (V-004): a hard strike calls a bolt down from the clouds onto the struck key,
    with forks, a double flicker, a glow where it lands and a flash over the whole sky.
    When nobody plays, faint sheet lightning flickers in the distance now and then.

    Layer type "lightning". Parameters:
      threshold 0–1   velocity a strike needs for a bolt
      flash     0–2   strength of the sky flash
      forks     0–6   forks per bolt;  width 0.3–3 bolt thickness;  jagged 0.05–0.6
      colour          bolt / flash colour (the bolt mixes in the note colour)
      noteColour 0–1  how much of the note colour the bolt takes
      ambient   0–2   distant sheet lightning when idle (0 = none)
      top       0–0.8 where bolts start (fraction of the sky height, 0 = window top)
*/
class LightningLayer final : public RenderLayer
{
public:
    LightningLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    static constexpr int maxBolts = 4;
    static constexpr float boltLife = 0.55f;

    struct Bolt
    {
        LightningBolt shape;
        float age = 1.0e9f;
        float strength = 0.0f;
        float x = 0.0f;   // landing point
        Rgba colour;
        bool active() const noexcept { return age < boltLife; }
    };

    float threshold = 0.55f, flash = 1.0f, width = 1.0f, jagged = 0.3f, noteColour = 0.35f, ambient = 1.0f, top = 0.05f;
    int forks = 3;
    Rgba colour;

    std::array<Bolt, maxBolts> bolts;
    float flashLevel = 0.0f;
    float sheetTimer = 4.0f, sheetLevel = 0.0f, sheetX = 0.5f;
    float boltCooldown = 0.0f;

    WeatherInput input;
    SpriteBatch sprites { maxBolts * LightningBolt::maxSegments * 2 + 32 };
    juce::Random random;

    void launch (const WeatherInput::Strike& strike, const FrameContext& frame);
    static float flicker (float age) noexcept;
};
} // namespace glitter::render
