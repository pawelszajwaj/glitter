#include "BackgroundLayer.h"

#include "QuadBatch.h"

namespace glitter::render
{
void BackgroundLayer::render (const FrameContext& frame)
{
    const auto& theme = frame.settings.theme;
    frame.quads.addVerticalGradient (frame.view, theme.backgroundTop, theme.backgroundBottom);
}
} // namespace glitter::render
