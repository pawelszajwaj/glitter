#include "SpriteBatch.h"

#include <cmath>

namespace glitter::render
{
using namespace juce::gl;

namespace
{
const char* const vertexShaderSource = R"(
attribute vec2 position;
attribute vec2 uv;
attribute vec4 colour;
attribute vec2 style;
uniform vec2 viewSize;
varying vec2 vUv;
varying vec4 vColour;
varying vec2 vStyle;

void main()
{
    vUv = uv;
    vColour = colour;
    vStyle = style;
    gl_Position = vec4 (position.x / viewSize.x * 2.0 - 1.0,
                        1.0 - position.y / viewSize.y * 2.0,
                        0.0, 1.0);
}
)";

// style.x = core (white-hot centre), style.y = ring thickness (0 = filled spot).
const char* const fragmentShaderSource = R"(
varying vec2 vUv;
varying vec4 vColour;
varying vec2 vStyle;

void main()
{
    float d = length (vUv);

    if (vStyle.y > 0.0)
        d = abs (d - (1.0 - vStyle.y)) / vStyle.y;

    d = clamp (d, 0.0, 1.0);
    float glow = (1.0 - d) * (1.0 - d);
    float core = clamp (1.0 - d * 2.5, 0.0, 1.0) * vStyle.x;
    vec3 rgb = mix (vColour.rgb, vec3 (1.0), core * 0.7);
    gl_FragColor = vec4 (rgb, vColour.a * min (1.0, glow + core));
}
)";
} // namespace

SpriteBatch::SpriteBatch (int maxSprites) : capacity (maxSprites)
{
    vertices.reserve (static_cast<size_t> (capacity) * 6);
}

bool SpriteBatch::create (juce::OpenGLContext& context)
{
    shader = std::make_unique<juce::OpenGLShaderProgram> (context);

    if (! shader->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vertexShaderSource))
        || ! shader->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fragmentShaderSource))
        || ! shader->link())
    {
        DBG ("SpriteBatch shader error: " << shader->getLastError());
        jassertfalse;
        shader = nullptr;
        return false;
    }

    viewSizeUniform = std::make_unique<juce::OpenGLShaderProgram::Uniform> (*shader, "viewSize");
    const juce::OpenGLShaderProgram::Attribute position (*shader, "position");
    const juce::OpenGLShaderProgram::Attribute uv (*shader, "uv");
    const juce::OpenGLShaderProgram::Attribute colour (*shader, "colour");
    const juce::OpenGLShaderProgram::Attribute style (*shader, "style");

    glGenVertexArrays (1, &vao);
    glBindVertexArray (vao);
    glGenBuffers (1, &vbo);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);

    const auto attrib = [] (const juce::OpenGLShaderProgram::Attribute& a, GLint size, size_t offset)
    {
        glEnableVertexAttribArray (a.attributeID);
        glVertexAttribPointer (a.attributeID, size, GL_FLOAT, GL_FALSE, sizeof (Vertex), reinterpret_cast<const void*> (offset));
    };

    attrib (position, 2, offsetof (Vertex, x));
    attrib (uv, 2, offsetof (Vertex, u));
    attrib (colour, 4, offsetof (Vertex, r));
    attrib (style, 2, offsetof (Vertex, core));

    glBindVertexArray (0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);
    return true;
}

void SpriteBatch::release()
{
    if (vbo != 0)  glDeleteBuffers (1, &vbo);
    if (vao != 0)  glDeleteVertexArrays (1, &vao);
    vbo = vao = 0;

    viewSizeUniform = nullptr;
    shader = nullptr;
    vertices.clear();
}

void SpriteBatch::addOriented (float cx, float cy, float dx, float dy, float halfLength, float halfWidth,
                               Rgba colour, float core, float ring)
{
    if (colour.a <= 0.002f || halfLength <= 0.0f || halfWidth <= 0.0f
        || vertices.size() + 6 > static_cast<size_t> (capacity) * 6)
        return;

    const float px = -dy, py = dx;

    const auto corner = [&] (float along, float across) -> Vertex
    {
        return { cx + dx * halfLength * along + px * halfWidth * across,
                 cy + dy * halfLength * along + py * halfWidth * across,
                 across, along, colour.r, colour.g, colour.b, colour.a, core, ring };
    };

    const auto v00 = corner (-1.0f, -1.0f), v01 = corner (-1.0f, 1.0f);
    const auto v10 = corner (1.0f, -1.0f),  v11 = corner (1.0f, 1.0f);

    vertices.push_back (v00);
    vertices.push_back (v01);
    vertices.push_back (v10);
    vertices.push_back (v01);
    vertices.push_back (v11);
    vertices.push_back (v10);
}

void SpriteBatch::addSpot (float cx, float cy, float radiusX, float radiusY, Rgba colour, float core)
{
    addOriented (cx, cy, 0.0f, 1.0f, radiusY, radiusX, colour, core, 0.0f);
}

void SpriteBatch::addStreak (float x0, float y0, float x1, float y1, float halfWidth, Rgba colour, float core)
{
    const float dx = x1 - x0, dy = y1 - y0;
    const float length = std::sqrt (dx * dx + dy * dy);

    if (length < 1.0e-3f)
    {
        addSpot (x0, y0, halfWidth, halfWidth, colour, core);
        return;
    }

    // Pad the ends by the width so the soft tips reach the end points.
    addOriented ((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, dx / length, dy / length,
                 length * 0.5f + halfWidth, halfWidth, colour, core, 0.0f);
}

void SpriteBatch::addRing (float cx, float cy, float radiusX, float radiusY, float thickness, Rgba colour)
{
    addOriented (cx, cy, 0.0f, 1.0f, radiusY, radiusX, colour, 0.0f, juce::jlimit (0.02f, 1.0f, thickness));
}

void SpriteBatch::flush (float viewWidth, float viewHeight, bool additive)
{
    if (shader == nullptr || vertices.empty())
    {
        vertices.clear();
        return;
    }

    glBlendFunc (GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);

    shader->use();
    viewSizeUniform->set (viewWidth, viewHeight);

    glBindVertexArray (vao);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);
    glBufferData (GL_ARRAY_BUFFER, static_cast<GLsizeiptr> (vertices.size() * sizeof (Vertex)),
                  vertices.data(), GL_STREAM_DRAW);
    glDrawArrays (GL_TRIANGLES, 0, static_cast<GLsizei> (vertices.size()));
    glBindVertexArray (0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);

    vertices.clear();   // keeps capacity
}
} // namespace glitter::render
