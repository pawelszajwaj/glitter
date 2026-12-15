#pragma once

#include <juce_opengl/juce_opengl.h>

#include "Rgba.h"

#include <vector>

namespace glitter::render
{
/** Batches solid / vertically-graded rectangles and draws them in one call.

    Coordinates are physical pixels with (0, 0) top-left. Layers append quads during
    render(); the Renderer calls flush() after each layer. The vertex buffer keeps its
    capacity between frames, so steady-state frames do not allocate.

    GL thread only: create() in newOpenGLContextCreated, release() in openGLContextClosing.
*/
class QuadBatch
{
public:
    QuadBatch();

    bool create (juce::OpenGLContext& context);
    void release();

    /** Sets the target size (physical pixels) for the following flushes. */
    void setViewSize (float width, float height) noexcept   { viewWidth = width; viewHeight = height; }

    void addRect (juce::Rectangle<float> r, Rgba colour);
    void addVerticalGradient (juce::Rectangle<float> r, Rgba top, Rgba bottom);
    void addHorizontalGradient (juce::Rectangle<float> r, Rgba left, Rgba right);

    /** A rectangle with its own colour at each corner (bilinear blend). */
    void addQuad (juce::Rectangle<float> r, Rgba topLeft, Rgba topRight, Rgba bottomLeft, Rgba bottomRight);

    /** Draws everything added since the last flush, then empties the batch. */
    void flush();

private:
    struct Vertex
    {
        float x, y;
        float r, g, b, a;
    };

    std::vector<Vertex> vertices;
    std::unique_ptr<juce::OpenGLShaderProgram> shader;
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> viewSizeUniform;
    juce::uint32 vao = 0, vbo = 0;
    float viewWidth = 1.0f, viewHeight = 1.0f;

    void addVertex (float x, float y, const Rgba& c) { vertices.push_back ({ x, y, c.r, c.g, c.b, c.a }); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QuadBatch)
};
} // namespace glitter::render
