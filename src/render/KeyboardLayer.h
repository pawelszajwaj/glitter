#pragma once

#include "RenderLayer.h"
#include "QuadBatch.h"

namespace glitter::render
{
/** Draws the piano keyboard from KeyboardState: white and black keys, pressed keys lit
    with brightness from velocity, pedal-sustained keys in a separate colour, a short fade
    after a note ends, and a soft glow above every lit key.
*/
class KeyboardLayer final : public RenderLayer
{
public:
    struct Colours
    {
        Rgba whiteTop    { 0.78f, 0.79f, 0.82f, 1.0f };
        Rgba whiteBottom { 0.94f, 0.95f, 0.97f, 1.0f };
        Rgba blackTop    { 0.07f, 0.07f, 0.09f, 1.0f };
        Rgba blackBottom { 0.19f, 0.19f, 0.22f, 1.0f };
        Rgba bed         { 0.02f, 0.02f, 0.03f, 1.0f };
        Rgba rail        { 0.10f, 0.10f, 0.13f, 1.0f };
        Rgba pressed     { 0.22f, 0.76f, 1.00f, 1.0f };  // finger on the key
        Rgba sustained   { 0.64f, 0.40f, 1.00f, 1.0f };  // held by the pedal only
    };

    void render (const FrameContext& frame) override;

    Colours colours;

private:
    struct Light
    {
        float amount = 0.0f;   // 0 = unlit, 1 = full
        Rgba colour;
    };

    Light getLight (int note, const FrameContext& frame) const noexcept;
};
} // namespace glitter::render
