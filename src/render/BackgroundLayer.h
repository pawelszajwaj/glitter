#pragma once

#include "RenderLayer.h"

#include <atomic>
#include <memory>

namespace glitter::render
{
/** The theme's background: a vertical gradient over the whole view, optionally with the
    user's own picture on top. First scene layer.

    Layer type "background" (V-001). Parameters:
      style       gradient (theme top -> bottom) | flat (bottom colour) | inverted (bottom -> top)
      brightness  0–4, multiplies the colours (1 = the theme's colours)
      tint        colour the background (and picture) is multiplied by (white = none)
    V-006, a picture over the colours:
      image         path of a PNG / JPG file (empty = none)
      imageFit      cover (fills, crops) | contain (whole picture, colour around it) | stretch
      imageOpacity  0–1, how much of the picture covers the colours

    The picture is decoded on a background thread when the path changes (larger than 4096 px
    is scaled down) and uploaded to a texture once, on the GL thread; steady-state frames
    allocate nothing. A missing or unreadable file is logged and the colours show instead.
*/
class BackgroundLayer final : public RenderLayer
{
public:
    BackgroundLayer();
    ~BackgroundLayer() override;

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

    /** Reads and decodes a picture for the background (any thread). Null image if the file
        is missing or not a picture; `error` says why. Scaled down to fit maxImageSize. */
    static juce::Image loadImage (const juce::File& file, juce::String& error);

    static constexpr int maxImageSize = 4096;

private:
    enum Style { gradient, flat, inverted };
    enum Fit { cover, contain, stretch };

    struct Loader;   // shared with the decoding thread

    int style = gradient;
    float brightness = 1.0f;
    Rgba tint { 1.0f, 1.0f, 1.0f, 1.0f };
    int fit = cover;
    float imageOpacity = 1.0f;
    juce::String imagePath;          // as last applied

    std::shared_ptr<Loader> loader;
    int wantedGeneration = 0;        // GL thread: generation of imagePath
    int textureGeneration = -1;      // generation the texture holds
    int imageWidth = 0, imageHeight = 0;

    std::unique_ptr<juce::OpenGLShaderProgram> shader;
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> viewSizeUniform, colourUniform, textureUniform;
    juce::uint32 vao = 0, vbo = 0, texture = 0;

    void requestImage();
    void uploadReadyImage();
    void drawImage (const FrameContext& frame, Rgba colour);
};
} // namespace glitter::render
