#pragma once

#include "RenderLayer.h"
#include "SpriteBatch.h"
#include "WeatherInput.h"

#include <array>

namespace glitter::render
{
/** Drifting clouds (V-004): a band of soft, lumpy puffs that slides sideways and wraps.
    Hard strikes light the clouds from inside for a moment (a flicker, like distant
    lightning), softer playing warms their undersides in the note colours.

    Layer type "clouds". Parameters:
      cover   0–1    how many puffs (0 = clear sky)
      height  0.1–1  how far down the band reaches (fraction of the sky above the keyboard)
      speed   0–3    drift speed;  size 0.3–3 puff size
      colour         cloud body;   lit  colour of the lit undersides
      flash   0–2    strength of the inner flicker on hard strikes;  threshold 0–1 velocity
*/
class CloudLayer final : public RenderLayer
{
public:
    CloudLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    static constexpr int maxPuffs = 64;
    static constexpr int lumpsPerPuff = 4;

    struct Puff
    {
        float x;        // 0–1 of the width (wraps)
        float y;        // 0–1 of the band
        float size;     // relative
        float speed;    // relative
        float shade;    // 0 dark – 1 light
        float glow = 0.0f;   // lit from inside, decays
        Rgba glowColour;
    };

    float cover = 0.6f, height = 0.45f, speed = 1.0f, size = 1.0f, flash = 1.0f, threshold = 0.6f;
    Rgba colour, lit;

    std::array<Puff, maxPuffs> puffs {};
    WeatherInput input;
    SpriteBatch sprites { maxPuffs * lumpsPerPuff * 2 + 8 };
    juce::Random random;
};
} // namespace glitter::render
