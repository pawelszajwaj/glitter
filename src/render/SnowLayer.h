#pragma once

#include "RenderLayer.h"
#include "SpriteBatch.h"
#include "WeatherInput.h"

#include <array>

namespace glitter::render
{
/** Falling snow (V-004): soft flakes at three depths drifting down and swaying in the wind.
    A strike sends a gust up from the key that throws the nearby flakes up and aside; flakes
    passing through the light of sounding notes glow in their colour. Playing harder makes
    it snow a little more.

    Layer type "snow". Parameters:
      density 0–3   flakes;   react 0–2  more snow while playing
      size    0.3–3 flake size;  speed 0.2–3 fall speed;  wind -2–2;  sway 0–3
      gust    0–3   how hard strikes blow the flakes;  glow 0–2 how much notes light them
      colour        flake colour
*/
class SnowLayer final : public RenderLayer
{
public:
    SnowLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    static constexpr int maxFlakes = 2200;

    struct Flake { float x, y, vx, vy, depth, phase, size, spin; };

    float density = 1.0f, react = 0.5f, size = 1.0f, speed = 1.0f, wind = 0.2f, sway = 1.0f, gust = 1.0f, glow = 1.0f;
    Rgba colour;

    std::array<Flake, maxFlakes> flakes {};
    int numFlakes = 0;
    float spawnDebt = 0.0f;

    WeatherInput input;
    SpriteBatch sprites { maxFlakes + 8 };
    juce::Random random;

    float rand (float lo, float hi) noexcept { return lo + (hi - lo) * random.nextFloat(); }
    void spawn (const FrameContext& frame, bool anywhere);
};
} // namespace glitter::render
