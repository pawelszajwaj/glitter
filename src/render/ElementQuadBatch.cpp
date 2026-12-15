#include "ElementQuadBatch.h"

namespace glitter::render
{
using namespace juce::gl;

namespace
{
const char* const vertexShaderSource = R"(
attribute vec2 position;
attribute vec2 uv;
attribute vec4 colour;
attribute vec4 params;
uniform vec2 viewSize;
varying vec2 vUv;
varying vec4 vColour;
varying vec4 vParams;
varying vec2 vPixel;

void main()
{
    vUv = uv;
    vColour = colour;
    vParams = params;
    vPixel = position;
    gl_Position = vec4 (position.x / viewSize.x * 2.0 - 1.0,
                        1.0 - position.y / viewSize.y * 2.0,
                        0.0, 1.0);
}
)";

// Shared helpers: small hashes (no sin()), value noise and a 4-octave fbm.
const char* const fragmentHeader = R"(
varying vec2 vUv;
varying vec4 vColour;
varying vec4 vParams;
varying vec2 vPixel;

float hash11 (float p)
{
    p = fract (p * 0.1031);
    p *= p + 33.33;
    p *= p + p;
    return fract (p);
}

float hash12 (vec2 p)
{
    vec3 p3 = fract (vec3 (p.xyx) * 0.1031);
    p3 += dot (p3, p3.yzx + 33.33);
    return fract ((p3.x + p3.y) * p3.z);
}

vec2 hash22 (vec2 p)
{
    vec3 p3 = fract (vec3 (p.xyx) * vec3 (0.1031, 0.1030, 0.0973));
    p3 += dot (p3, p3.yzx + 33.33);
    return fract ((p3.xx + p3.yz) * p3.zy);
}

float noise (vec2 p)
{
    vec2 i = floor (p);
    vec2 f = fract (p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix (mix (hash12 (i), hash12 (i + vec2 (1.0, 0.0)), u.x),
                mix (hash12 (i + vec2 (0.0, 1.0)), hash12 (i + vec2 (1.0, 1.0)), u.x), u.y);
}

float fbm (vec2 p)
{
    float v = 0.0;
    float a = 0.5;

    for (int i = 0; i < 4; ++i)
    {
        v += a * noise (p);
        p = p * 2.03 + vec2 (1.7, 9.2);
        a *= 0.5;
    }

    return v;
}
)";
} // namespace

ElementQuadBatch::ElementQuadBatch (int maxQuads)
    : maxVertices (static_cast<size_t> (juce::jmax (1, maxQuads)) * 6)
{
    vertices.reserve (maxVertices);
}

bool ElementQuadBatch::create (juce::OpenGLContext& context, const char* fragmentBody, const char* name)
{
    shader = std::make_unique<juce::OpenGLShaderProgram> (context);
    const auto fragment = juce::String (fragmentHeader) + fragmentBody;

    if (! shader->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vertexShaderSource))
        || ! shader->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fragment))
        || ! shader->link())
    {
        juce::Logger::writeToLog (juce::String (name) + " shader error: " + shader->getLastError());
        jassertfalse;
        shader = nullptr;
        return false;
    }

    viewSizeUniform = std::make_unique<juce::OpenGLShaderProgram::Uniform> (*shader, "viewSize");
    const juce::OpenGLShaderProgram::Attribute position (*shader, "position");
    const juce::OpenGLShaderProgram::Attribute uv (*shader, "uv");
    const juce::OpenGLShaderProgram::Attribute colour (*shader, "colour");
    const juce::OpenGLShaderProgram::Attribute params (*shader, "params");

    glGenVertexArrays (1, &vao);
    glBindVertexArray (vao);
    glGenBuffers (1, &vbo);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);

    const auto attribute = [] (const juce::OpenGLShaderProgram::Attribute& a, GLint size, size_t offset)
    {
        if (a.attributeID < 0)   // optimised away by the shader
            return;

        glEnableVertexAttribArray ((GLuint) a.attributeID);
        glVertexAttribPointer ((GLuint) a.attributeID, size, GL_FLOAT, GL_FALSE, sizeof (Vertex),
                               reinterpret_cast<const void*> (offset));
    };

    attribute (position, 2, offsetof (Vertex, x));
    attribute (uv, 2, offsetof (Vertex, u));
    attribute (colour, 4, offsetof (Vertex, r));
    attribute (params, 4, offsetof (Vertex, p0));

    glBindVertexArray (0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);
    return true;
}

void ElementQuadBatch::release()
{
    if (vbo != 0)  glDeleteBuffers (1, &vbo);
    if (vao != 0)  glDeleteVertexArrays (1, &vao);
    vbo = vao = 0;

    viewSizeUniform = nullptr;
    shader = nullptr;
    vertices.clear();
}

void ElementQuadBatch::addRect (juce::Rectangle<float> r, float u0, float v0, float u1, float v1, Rgba c, Params p)
{
    if (r.isEmpty() || ! hasRoomForQuad())
        return;

    const auto x1 = r.getX(), y1 = r.getY(), x2 = r.getRight(), y2 = r.getBottom();
    const Vertex tl { x1, y1, u0, v0, c.r, c.g, c.b, c.a, p.p0, p.p1, p.p2, p.p3 };
    const Vertex tr { x2, y1, u1, v0, c.r, c.g, c.b, c.a, p.p0, p.p1, p.p2, p.p3 };
    const Vertex bl { x1, y2, u0, v1, c.r, c.g, c.b, c.a, p.p0, p.p1, p.p2, p.p3 };
    const Vertex br { x2, y2, u1, v1, c.r, c.g, c.b, c.a, p.p0, p.p1, p.p2, p.p3 };

    vertices.push_back (tl);
    vertices.push_back (tr);
    vertices.push_back (bl);
    vertices.push_back (tr);
    vertices.push_back (br);
    vertices.push_back (bl);
}

void ElementQuadBatch::addOriented (float cx, float cy, float dx, float dy, float halfLength, float halfWidth,
                                    Rgba c, Params p)
{
    if (! hasRoomForQuad() || halfLength <= 0.0f || halfWidth <= 0.0f)
        return;

    const float px = -dy, py = dx;   // perpendicular

    const auto corner = [&] (float along, float across) -> Vertex
    {
        return { cx + dx * halfLength * along + px * halfWidth * across,
                 cy + dy * halfLength * along + py * halfWidth * across,
                 across, along, c.r, c.g, c.b, c.a, p.p0, p.p1, p.p2, p.p3 };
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

bool ElementQuadBatch::use (float viewWidth, float viewHeight)
{
    if (shader == nullptr)
        return false;

    shader->use();
    viewSizeUniform->set (viewWidth, viewHeight);
    return true;
}

void ElementQuadBatch::draw()
{
    if (shader != nullptr && ! vertices.empty())
    {
        glBindVertexArray (vao);
        glBindBuffer (GL_ARRAY_BUFFER, vbo);
        glBufferData (GL_ARRAY_BUFFER, static_cast<GLsizeiptr> (vertices.size() * sizeof (Vertex)),
                      vertices.data(), GL_STREAM_DRAW);
        glDrawArrays (GL_TRIANGLES, 0, static_cast<GLsizei> (vertices.size()));
        glBindVertexArray (0);
        glBindBuffer (GL_ARRAY_BUFFER, 0);
    }

    vertices.clear();   // keeps capacity
}

std::unique_ptr<juce::OpenGLShaderProgram::Uniform> makeUniform (juce::OpenGLShaderProgram* program, const char* name)
{
    if (program == nullptr)
        return nullptr;

    return std::make_unique<juce::OpenGLShaderProgram::Uniform> (*program, name);
}
} // namespace glitter::render
