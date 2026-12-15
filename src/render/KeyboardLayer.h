#pragma once

#include "RenderLayer.h"
#include "QuadBatch.h"

namespace glitter::render
{
/** Draws the piano keyboard from KeyboardState: white and black keys, pressed keys lit
    with brightness from velocity, pedal-sustained keys in a separate colour, a short fade
    after a note ends, and a soft glow above every lit key. Colours from the Theme: a held
    key lights in its note colour, a pedal-held key in the theme's sustained colour.
*/
class KeyboardLayer final : public RenderLayer
{
public:
    void render (const FrameContext& frame) override;

private:
    struct Light
    {
        float amount = 0.0f;   // 0 = unlit, 1 = full
        Rgba colour;
    };

    Light getLight (int note, const FrameContext& frame) const noexcept;
};
} // namespace glitter::render
