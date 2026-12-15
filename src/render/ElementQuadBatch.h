#pragma once

#include <juce_opengl/juce_opengl.h>

#include "Rgba.h"

#include <vector>

namespace glitter::render
{
/** A batch of textured-by-shader quads for the element layers (V-003).

    Every vertex carries a position (physical pixels, y down), a 2D coordinate the fragment
    shader draws its shape from (`uv`), a colour and four free parameters (`params`, e.g. a
    seed, a length, a sprite kind). Each element layer brings its own fragment shader; this
    class adds the shared vertex shader, a few GLSL helpers (hash / value noise / fbm) and
    the buffer handling.

    Capacity is fixed when constructed: quads past it are dropped, so render() never
    allocates. GL thread only: create() in contextCreated(), release() in contextClosing().
*/
class ElementQuadBatch
{
public:
    struct Vertex
    {
        float x, y;          // physical pixels
        float u, v;          // shape coordinate for the fragment shader
        float r, g, b, a;
        float p0, p1, p2, p3;
    };

    struct Params
    {
        float p0 = 0.0f, p1 = 0.0f, p2 = 0.0f, p3 = 0.0f;
    };

    explicit ElementQuadBatch (int maxQuads);

    /** Compiles the shader: the shared vertex shader + GLSL helpers + `fragmentBody`. The
        body sees `varying vec2 vUv; varying vec4 vColour; varying vec4 vParams;
        varying vec2 vPixel;` and the helpers `hash11 hash12 hash22 noise fbm`. */
    bool create (juce::OpenGLContext& context, const char* fragmentBody, const char* name);
    void release();

    bool isReady() const noexcept   { return shader != nullptr; }

    /** The compiled program, to look up the layer's own uniforms (after create()). */
    juce::OpenGLShaderProgram* getProgram() const noexcept   { return shader.get(); }

    /** Axis-aligned rectangle; uv runs from (u0, v0) at the top-left to (u1, v1) at the bottom-right. */
    void addRect (juce::Rectangle<float> r, float u0, float v0, float u1, float v1, Rgba colour, Params params);

    /** A quad centred on (cx, cy), its long axis along the unit vector (dx, dy).
        uv: u = -1..1 across, v = -1..1 along (v = 1 at the end the direction points to). */
    void addOriented (float cx, float cy, float dx, float dy, float halfLength, float halfWidth,
                      Rgba colour, Params params);

    bool isEmpty() const noexcept   { return vertices.empty(); }

    /** Binds the shader and sets `viewSize` (call before setting the layer's own uniforms). */
    bool use (float viewWidth, float viewHeight);

    /** Draws everything added since the last draw (shader must be in use), then empties the batch. */
    void draw();

    /** Drops everything added since the last draw. */
    void clear() noexcept   { vertices.clear(); }

private:
    size_t maxVertices;
    std::vector<Vertex> vertices;
    std::unique_ptr<juce::OpenGLShaderProgram> shader;
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> viewSizeUniform;
    juce::uint32 vao = 0, vbo = 0;

    bool hasRoomForQuad() const noexcept   { return vertices.size() + 6 <= maxVertices; }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ElementQuadBatch)
};

/** Makes a uniform of `program` (nullptr if the program is null). For contextCreated(). */
std::unique_ptr<juce::OpenGLShaderProgram::Uniform> makeUniform (juce::OpenGLShaderProgram* program, const char* name);
} // namespace glitter::render
