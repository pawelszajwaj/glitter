#pragma once

#include "RenderLayer.h"

namespace glitter::render
{
/** The theme's background: a vertical gradient over the whole view. First scene layer. */
class BackgroundLayer final : public RenderLayer
{
public:
    void render (const FrameContext& frame) override;
};
} // namespace glitter::render
