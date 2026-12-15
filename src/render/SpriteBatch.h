#pragma once

#include <juce_opengl/juce_opengl.h>

#include "Rgba.h"

#include <vector>

namespace glitter::render
{
/** Soft glowing sprites for the weather layers (V-004): round spots, streaks along a
    direction and rings, all with a soft falloff and an optional bright core.

    Coordinates are physical pixels, (0, 0) top-left. Fixed capacity: the vertex buffer is
    reserved once, sprites beyond it are dropped, so render() never allocates. A layer adds
    sprites, then calls flush() (additive or normal alpha blending); flush may be called
    several times per frame.

    GL thread only: create() in contextCreated(), release() in contextClosing().
*/
class SpriteBatch
{
public:
    explicit SpriteBatch (int maxSprites);

    bool create (juce::OpenGLContext& context);
    void release();
    bool isReady() const noexcept   { return shader != nullptr; }

    /** Round / elliptical soft spot. `core` 0–1: white-hot centre. */
    void addSpot (float cx, float cy, float radiusX, float radiusY, Rgba colour, float core = 0.0f);

    /** Soft spot stretched from (x0, y0) to (x1, y1); thickest in the middle. */
    void addStreak (float x0, float y0, float x1, float y1, float halfWidth, Rgba colour, float core = 0.0f);

    /** Soft ring (outline of an ellipse). `thickness` 0–1 of the radius. */
    void addRing (float cx, float cy, float radiusX, float radiusY, float thickness, Rgba colour);

    /** Draws everything added since the last flush, then empties the batch. */
    void flush (float viewWidth, float viewHeight, bool additive);

private:
    struct Vertex
    {
        float x, y;
        float u, v;
        float r, g, b, a;
        float core, ring;
    };

    int capacity;
    std::vector<Vertex> vertices;
    std::unique_ptr<juce::OpenGLShaderProgram> shader;
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> viewSizeUniform;
    juce::uint32 vao = 0, vbo = 0;

    void addOriented (float cx, float cy, float dx, float dy, float halfLength, float halfWidth,
                      Rgba colour, float core, float ring);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpriteBatch)
};
} // namespace glitter::render
