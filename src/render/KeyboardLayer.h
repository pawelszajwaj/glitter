#pragma once

#include "RenderLayer.h"
#include "QuadBatch.h"

namespace glitter::render
{
/** Draws the piano keyboard from KeyboardState: white and black keys, pressed keys lit
    with brightness from velocity (a pedal-held key lights exactly like a held one), a short
    fade after a note ends, and a soft glow above every lit key, in the note's Theme colour.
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
