#include "BackgroundLayer.h"

#include "LayerRegistry.h"
#include "QuadBatch.h"

namespace glitter::render
{
namespace
{
const LayerRegistration registration { LayerType::of<BackgroundLayer> ("background", "Background") };
} // namespace

ParamSpecs BackgroundLayer::getParamSpecs()
{
    return { ParamSpec::choice ("style", "Style", { "gradient", "flat", "inverted" }, gradient),
             ParamSpec::number ("brightness", "Brightness", 1.0f, 0.0f, 4.0f),
             ParamSpec::colour ("tint", "Tint", { 1.0f, 1.0f, 1.0f, 1.0f }) };
}

void BackgroundLayer::applyParams (const LayerParams& p)
{
    style = p.getChoice ("style", gradient);
    brightness = p.getNumber ("brightness", 1.0f);
    tint = p.getColour ("tint", { 1.0f, 1.0f, 1.0f, 1.0f });
}

void BackgroundLayer::render (const FrameContext& frame)
{
    const auto& theme = frame.settings.theme;
    auto top = theme.backgroundTop, bottom = theme.backgroundBottom;

    if (style == flat)
        top = bottom;
    else if (style == inverted)
        std::swap (top, bottom);

    const auto adjust = [this] (Rgba c)
    {
        return Rgba { juce::jmin (1.0f, c.r * brightness * tint.r), juce::jmin (1.0f, c.g * brightness * tint.g),
                      juce::jmin (1.0f, c.b * brightness * tint.b), c.a * tint.a };
    };

    frame.quads.addVerticalGradient (frame.view, adjust (top), adjust (bottom));
}
} // namespace glitter::render
