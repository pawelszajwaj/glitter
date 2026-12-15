#include "BackgroundLayer.h"

#include "LayerRegistry.h"
#include "QuadBatch.h"

namespace glitter::render
{
using namespace juce::gl;

namespace
{
const LayerRegistration registration { LayerType::of<BackgroundLayer> ("background", "Background") };

const char* const vertexShaderSource = R"(
attribute vec2 position;
attribute vec2 uv;
uniform vec2 viewSize;
varying vec2 vUv;

void main()
{
    vUv = uv;
    gl_Position = vec4 (position.x / viewSize.x * 2.0 - 1.0,
                        1.0 - position.y / viewSize.y * 2.0,
                        0.0, 1.0);
}
)";

const char* const fragmentShaderSource = R"(
varying vec2 vUv;
uniform sampler2D image;
uniform vec4 colour;

void main()
{
    vec4 c = texture2D (image, vUv);
    gl_FragColor = vec4 (c.rgb * colour.rgb, c.a * colour.a);
}
)";

struct Vertex
{
    float x, y, u, v;
};
} // namespace

/** The newest decoded picture, handed from the decoding thread to the GL thread. */
struct BackgroundLayer::Loader
{
    juce::SpinLock lock;
    juce::Image image;          // under lock
    int generation = -1;        // under lock: what `image` was loaded for
};

BackgroundLayer::BackgroundLayer()
    : loader (std::make_shared<Loader>())
{
}

BackgroundLayer::~BackgroundLayer() = default;

ParamSpecs BackgroundLayer::getParamSpecs()
{
    return { ParamSpec::choice ("style", "Style", { "gradient", "flat", "inverted" }, gradient),
             ParamSpec::number ("brightness", "Brightness", 1.0f, 0.0f, 4.0f),
             ParamSpec::colour ("tint", "Tint", { 1.0f, 1.0f, 1.0f, 1.0f }),
             ParamSpec::file ("image", "Picture", "*.png;*.jpg;*.jpeg"),
             ParamSpec::choice ("imageFit", "Picture fit", { "cover", "contain", "stretch" }, cover),
             ParamSpec::number ("imageOpacity", "Picture opacity", 1.0f, 0.0f, 1.0f) };
}

void BackgroundLayer::applyParams (const LayerParams& p)
{
    style = p.getChoice ("style", gradient);
    brightness = p.getNumber ("brightness", 1.0f);
    tint = p.getColour ("tint", { 1.0f, 1.0f, 1.0f, 1.0f });
    fit = p.getChoice ("imageFit", cover);
    imageOpacity = p.getNumber ("imageOpacity", 1.0f);

    const auto& path = p.getFile ("image");

    if (path != imagePath)   // a String compare and a ref-counted copy: no allocation
    {
        imagePath = path;
        requestImage();
    }
}

juce::Image BackgroundLayer::loadImage (const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "file not found";
        return {};
    }

    auto image = juce::ImageFileFormat::loadFrom (file);

    if (! image.isValid())
    {
        error = "not a picture Glitter can read (PNG or JPG)";
        return {};
    }

    const auto biggest = juce::jmax (image.getWidth(), image.getHeight());

    if (biggest > maxImageSize)
    {
        const auto s = (double) maxImageSize / biggest;
        image = image.rescaled (juce::jmax (1, juce::roundToInt (image.getWidth() * s)),
                                juce::jmax (1, juce::roundToInt (image.getHeight() * s)),
                                juce::Graphics::highResamplingQuality);
    }

    return image.convertedToFormat (juce::Image::ARGB);
}

void BackgroundLayer::requestImage()
{
    // GL thread, only when the path changed: starting the thread allocates, once per change.
    const auto generation = ++wantedGeneration;

    if (imagePath.isEmpty())
        return;   // render() drops the texture: its generation no longer matches

    juce::Thread::launch ([state = loader, path = imagePath, generation]
    {
        juce::String error;
        auto image = loadImage (juce::File (path), error);

        if (image.isValid())
            juce::Logger::writeToLog ("Background: picture " + path + " (" + juce::String (image.getWidth()) + " x "
                                      + juce::String (image.getHeight()) + ")");
        else
            juce::Logger::writeToLog ("Background: picture " + path + ": " + error + "; showing the colours instead");

        const juce::SpinLock::ScopedLockType lock (state->lock);

        if (generation > state->generation)
        {
            state->image = std::move (image);   // the older one (if any) is freed with `image`
            state->generation = generation;
        }
    });
}

void BackgroundLayer::contextCreated (juce::OpenGLContext& context)
{
    shader = std::make_unique<juce::OpenGLShaderProgram> (context);

    if (! shader->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vertexShaderSource))
        || ! shader->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fragmentShaderSource))
        || ! shader->link())
    {
        DBG ("BackgroundLayer shader error: " << shader->getLastError());
        jassertfalse;
        shader = nullptr;
        return;
    }

    viewSizeUniform = std::make_unique<juce::OpenGLShaderProgram::Uniform> (*shader, "viewSize");
    colourUniform = std::make_unique<juce::OpenGLShaderProgram::Uniform> (*shader, "colour");
    textureUniform = std::make_unique<juce::OpenGLShaderProgram::Uniform> (*shader, "image");
    const juce::OpenGLShaderProgram::Attribute position (*shader, "position");
    const juce::OpenGLShaderProgram::Attribute uv (*shader, "uv");

    glGenVertexArrays (1, &vao);
    glBindVertexArray (vao);
    glGenBuffers (1, &vbo);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);
    glBufferData (GL_ARRAY_BUFFER, 6 * sizeof (Vertex), nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray (position.attributeID);
    glVertexAttribPointer (position.attributeID, 2, GL_FLOAT, GL_FALSE, sizeof (Vertex),
                           reinterpret_cast<const void*> (offsetof (Vertex, x)));
    glEnableVertexAttribArray (uv.attributeID);
    glVertexAttribPointer (uv.attributeID, 2, GL_FLOAT, GL_FALSE, sizeof (Vertex),
                           reinterpret_cast<const void*> (offsetof (Vertex, u)));

    glBindVertexArray (0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);

    textureGeneration = -1;   // the decoded picture stays in the loader: upload it again here
}

void BackgroundLayer::contextClosing()
{
    if (texture != 0) glDeleteTextures (1, &texture);
    if (vbo != 0)     glDeleteBuffers (1, &vbo);
    if (vao != 0)     glDeleteVertexArrays (1, &vao);
    texture = vbo = vao = 0;
    textureGeneration = -1;

    viewSizeUniform = nullptr;
    colourUniform = nullptr;
    textureUniform = nullptr;
    shader = nullptr;
}

void BackgroundLayer::uploadReadyImage()
{
    if (textureGeneration == wantedGeneration || shader == nullptr)
        return;

    juce::Image image;

    {
        const juce::SpinLock::ScopedTryLockType lock (loader->lock);

        if (! lock.isLocked() || loader->generation != wantedGeneration)
        {
            if (imagePath.isEmpty() && texture != 0)
            {
                glDeleteTextures (1, &texture);   // picture removed
                texture = 0;
                textureGeneration = wantedGeneration;
            }

            return;   // still decoding (or nothing to show)
        }

        image = loader->image;   // ref-counted: no copy of the pixels
    }

    textureGeneration = wantedGeneration;

    if (! image.isValid())
    {
        if (texture != 0)
            glDeleteTextures (1, &texture);

        texture = 0;
        return;
    }

    // One-time upload when the picture changes.
    if (texture == 0)
        glGenTextures (1, &texture);

    const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readOnly);
    glBindTexture (GL_TEXTURE_2D, texture);
    glPixelStorei (GL_UNPACK_ALIGNMENT, 4);
    glPixelStorei (GL_UNPACK_ROW_LENGTH, pixels.lineStride / pixels.pixelStride);
    glTexImage2D (GL_TEXTURE_2D, 0, GL_RGBA8, image.getWidth(), image.getHeight(), 0,
                  GL_BGRA, GL_UNSIGNED_BYTE, pixels.data);   // JUCE ARGB = BGRA bytes, premultiplied
    glPixelStorei (GL_UNPACK_ROW_LENGTH, 0);
    glGenerateMipmap (GL_TEXTURE_2D);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture (GL_TEXTURE_2D, 0);

    imageWidth = image.getWidth();
    imageHeight = image.getHeight();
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

    uploadReadyImage();

    if (texture != 0 && imageOpacity > 0.0f && imagePath.isNotEmpty())
    {
        frame.quads.flush();   // the colours first, then the picture over them
        drawImage (frame, { juce::jmin (1.0f, brightness * tint.r), juce::jmin (1.0f, brightness * tint.g),
                            juce::jmin (1.0f, brightness * tint.b), imageOpacity * tint.a });
    }
}

void BackgroundLayer::drawImage (const FrameContext& frame, Rgba colour)
{
    const auto view = frame.view;
    auto area = view;
    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
    const float iw = (float) imageWidth, ih = (float) imageHeight;

    if (iw <= 0.0f || ih <= 0.0f || view.isEmpty())
        return;

    if (fit == cover)
    {
        // Fill the view; crop the picture's overhanging sides evenly.
        const float s = juce::jmax (view.getWidth() / iw, view.getHeight() / ih);
        const float du = (1.0f - view.getWidth() / (iw * s)) * 0.5f;
        const float dv = (1.0f - view.getHeight() / (ih * s)) * 0.5f;
        u0 = du;  u1 = 1.0f - du;
        v0 = dv;  v1 = 1.0f - dv;
    }
    else if (fit == contain)
    {
        const float s = juce::jmin (view.getWidth() / iw, view.getHeight() / ih);
        area = juce::Rectangle<float> (iw * s, ih * s).withCentre (view.getCentre());
    }

    // Texture row 0 is the picture's top row, so v grows downwards like y.
    const Vertex quad[6] = { { area.getX(), area.getY(), u0, v0 },     { area.getRight(), area.getY(), u1, v0 },
                             { area.getX(), area.getBottom(), u0, v1 }, { area.getRight(), area.getY(), u1, v0 },
                             { area.getRight(), area.getBottom(), u1, v1 }, { area.getX(), area.getBottom(), u0, v1 } };

    // The picture is premultiplied: scale its colour by the alpha we want, blend with ONE.
    glBlendFunc (GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    shader->use();
    viewSizeUniform->set (view.getWidth(), view.getHeight());
    colourUniform->set (colour.r * colour.a, colour.g * colour.a, colour.b * colour.a, colour.a);
    textureUniform->set (0);

    glActiveTexture (GL_TEXTURE0);
    glBindTexture (GL_TEXTURE_2D, texture);
    glBindVertexArray (vao);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);
    glBufferSubData (GL_ARRAY_BUFFER, 0, sizeof (quad), quad);
    glDrawArrays (GL_TRIANGLES, 0, 6);
    glBindVertexArray (0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);
    glBindTexture (GL_TEXTURE_2D, 0);
    glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
} // namespace glitter::render
