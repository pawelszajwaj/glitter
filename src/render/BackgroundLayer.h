#pragma once

#include "RenderLayer.h"

namespace glitter::render
{
/** The theme's background: a vertical gradient over the whole view. First scene layer.

    Layer type "background" (V-001). Parameters:
      style       gradient (theme top -> bottom) | flat (bottom colour) | inverted (bottom -> top)
      brightness  0–4, multiplies the colours (1 = the theme's colours)
      tint        colour the background is multiplied by (white = none)
*/
class BackgroundLayer final : public RenderLayer
{
public:
    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void render (const FrameContext& frame) override;

private:
    enum Style { gradient, flat, inverted };

    int style = gradient;
    float brightness = 1.0f;
    Rgba tint { 1.0f, 1.0f, 1.0f, 1.0f };
};
} // namespace glitter::render
