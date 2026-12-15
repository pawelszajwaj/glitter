#pragma once

#include "RenderLayer.h"
#include "SpriteBatch.h"
#include "WeatherInput.h"

#include <array>

namespace glitter::render
{
/** Rain (V-004): falling streaks slanted by the wind, small splashes where they hit the
    keyboard line, and ripples spreading from struck keys. A gentle drizzle on its own;
    the harder and denser the playing, the heavier, faster and longer the rain. Drops falling
    through the light of sounding notes pick up their colour.

    Layer type "rain". Parameters:
      density 0–3   drops when nobody plays;   react 0–3  how much playing adds
      speed   0.3–3 fall speed;   wind -2–2 slant;   length 0.2–3 streak length
      colour        drop colour (alpha = brightness)
      tint    0–1   how much sounding notes colour the drops near them
      splashes on/off,  ripples on/off
*/
class RainLayer final : public RenderLayer
{
public:
    RainLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    static constexpr int maxDrops = 2400;
    static constexpr int maxSplashes = 1600;
    static constexpr int maxRipples = 96;

    struct Drop     { float x, y, speed, length, alpha, depth; };
    struct Splash   { float x, y, vx, vy, age, life, size; Rgba colour; };
    struct Ripple   { float x, y, age, life, size; Rgba colour; };

    float density = 1.0f, react = 1.0f, speed = 1.0f, wind = 0.3f, length = 1.0f, tint = 0.6f;
    Rgba colour;
    bool splashes = true, ripples = true;

    std::array<Drop, maxDrops> drops {};
    std::array<Splash, maxSplashes> splashPool {};
    std::array<Ripple, maxRipples> ripplePool {};
    int numDrops = 0, numSplashes = 0, numRipples = 0;
    float spawnDebt = 0.0f;

    WeatherInput input;
    SpriteBatch sprites { maxDrops + maxSplashes + maxRipples * 2 + 16 };
    juce::Random random;

    float rand (float lo, float hi) noexcept { return lo + (hi - lo) * random.nextFloat(); }
    void spawnDrop (const FrameContext& frame, float intensity, bool anywhere);
    void addSplash (float x, float y, float vx, float vy, float size, Rgba c, float life);
    void addRipple (float x, float y, float size, Rgba c, float life);
};
} // namespace glitter::render
