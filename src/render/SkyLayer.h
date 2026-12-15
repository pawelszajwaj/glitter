#pragma once

#include "RenderLayer.h"
#include "SpriteBatch.h"
#include "WeatherInput.h"

namespace glitter::render
{
/** A weather sky (V-004): a vertical gradient that brightens from its "quiet" colours towards
    its "lit" colours as the playing gets more intense, optional twinkling stars that fade as
    the sky lights up, and an optional sun with slowly turning rays that climbs with the
    playing and pulses on strikes. Replaces the plain background in weather setups.

    Layer type "sky". Parameters:
      top, horizon          colours when nobody plays (top of the window, keyboard line)
      topLit, horizonLit    colours at full intensity
      react   0–2   how much playing moves the sky towards the lit colours
      stars   0–2   star amount (0 = none)
      sun     on/off,  sunColour,  sunX 0–1,  sunHeight 0–1 (above the keyboard, quiet),
      sunRise 0–1   how far the sun climbs at full intensity,  sunSize 0.2–3
      rays    0–2   sun ray strength (0 = none)
*/
class SkyLayer final : public RenderLayer
{
public:
    SkyLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    Rgba top, horizon, topLit, horizonLit, sunColour;
    float react = 1.0f, stars = 0.0f, sunX = 0.5f, sunHeight = 0.2f, sunRise = 0.3f, sunSize = 1.0f, rays = 1.0f;
    bool sun = false;

    WeatherInput input;
    SpriteBatch sprites { 1200 };
    float pulse = 0.0f;
    float smoothActivity = 0.0f;

    static constexpr int numStars = 420;
    static constexpr int numRays = 14;
};
} // namespace glitter::render
