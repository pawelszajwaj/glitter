#pragma once

#include "RenderLayer.h"
#include "SpriteBatch.h"
#include "WeatherInput.h"

#include <array>

namespace glitter::render
{
/** Dust motes in warm air (V-004): tiny specks of light floating lazily, glinting as they
    turn. Strikes stir up a little cloud of motes that rise from the key and take on its
    colour; the sounding notes make the motes above them glow.

    Layer type "motes". Parameters:
      density 0–3   motes in the air;  stir 0–3 how many a strike lifts
      size    0.3–3 mote size;  speed 0–3 drift speed;  rise -1–2 upward drift
      colour        mote colour;  glow 0–2 how much notes light them
*/
class MotesLayer final : public RenderLayer
{
public:
    MotesLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    static constexpr int maxMotes = 1400;

    struct Mote { float x, y, vx, vy, age, life, size, phase; Rgba tint; float tintAmount; };

    float density = 1.0f, stir = 1.0f, size = 1.0f, speed = 1.0f, rise = 0.3f, glow = 1.0f;
    Rgba colour;

    std::array<Mote, maxMotes> motes {};
    int numMotes = 0, numAmbient = 0;

    WeatherInput input;
    SpriteBatch sprites { maxMotes + 8 };
    juce::Random random;

    float rand (float lo, float hi) noexcept { return lo + (hi - lo) * random.nextFloat(); }
};
} // namespace glitter::render
