#include "QuadBatch.h"

namespace glitter::render
{
using namespace juce::gl;

namespace
{
constexpr size_t initialQuadCapacity = 16384;

const char* const vertexShaderSource = R"(
attribute vec2 position;
attribute vec4 colour;
uniform vec2 viewSize;
varying vec4 vColour;

void main()
{
    vColour = colour;
    gl_Position = vec4 (position.x / viewSize.x * 2.0 - 1.0,
                        1.0 - position.y / viewSize.y * 2.0,
                        0.0, 1.0);
}
)";

const char* const fragmentShaderSource = R"(
varying vec4 vColour;

void main()
{
    gl_FragColor = vColour;
}
)";
} // namespace

QuadBatch::QuadBatch()
{
    vertices.reserve (initialQuadCapacity * 6);
}

bool QuadBatch::create (juce::OpenGLContext& context)
{
    shader = std::make_unique<juce::OpenGLShaderProgram> (context);

    if (! shader->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vertexShaderSource))
        || ! shader->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fragmentShaderSource))
        || ! shader->link())
    {
        DBG ("QuadBatch shader error: " << shader->getLastError());
        jassertfalse;
        shader = nullptr;
        return false;
    }

    viewSizeUniform = std::make_unique<juce::OpenGLShaderProgram::Uniform> (*shader, "viewSize");
    const juce::OpenGLShaderProgram::Attribute position (*shader, "position");
    const juce::OpenGLShaderProgram::Attribute colour (*shader, "colour");

    glGenVertexArrays (1, &vao);
    glBindVertexArray (vao);
    glGenBuffers (1, &vbo);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);

    glEnableVertexAttribArray (position.attributeID);
    glVertexAttribPointer (position.attributeID, 2, GL_FLOAT, GL_FALSE, sizeof (Vertex),
                           reinterpret_cast<const void*> (offsetof (Vertex, x)));
    glEnableVertexAttribArray (colour.attributeID);
    glVertexAttribPointer (colour.attributeID, 4, GL_FLOAT, GL_FALSE, sizeof (Vertex),
                           reinterpret_cast<const void*> (offsetof (Vertex, r)));

    glBindVertexArray (0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);
    return true;
}

void QuadBatch::release()
{
    if (vbo != 0)  glDeleteBuffers (1, &vbo);
    if (vao != 0)  glDeleteVertexArrays (1, &vao);
    vbo = vao = 0;

    viewSizeUniform = nullptr;
    shader = nullptr;
    vertices.clear();
}

void QuadBatch::addRect (juce::Rectangle<float> r, Rgba colour)
{
    addVerticalGradient (r, colour, colour);
}

void QuadBatch::addVerticalGradient (juce::Rectangle<float> r, Rgba top, Rgba bottom)
{
    addQuad (r, top, top, bottom, bottom);
}

void QuadBatch::addHorizontalGradient (juce::Rectangle<float> r, Rgba left, Rgba right)
{
    addQuad (r, left, right, left, right);
}

void QuadBatch::addQuad (juce::Rectangle<float> r, Rgba topLeft, Rgba topRight, Rgba bottomLeft, Rgba bottomRight)
{
    if (r.isEmpty())
        return;

    const auto x1 = r.getX(), y1 = r.getY(), x2 = r.getRight(), y2 = r.getBottom();

    addVertex (x1, y1, topLeft);
    addVertex (x2, y1, topRight);
    addVertex (x1, y2, bottomLeft);
    addVertex (x2, y1, topRight);
    addVertex (x2, y2, bottomRight);
    addVertex (x1, y2, bottomLeft);
}

void QuadBatch::flush()
{
    if (vertices.empty())
        return;

    if (shader != nullptr)
    {
        shader->use();
        viewSizeUniform->set (viewWidth, viewHeight);

        glBindVertexArray (vao);
        glBindBuffer (GL_ARRAY_BUFFER, vbo);
        glBufferData (GL_ARRAY_BUFFER, static_cast<GLsizeiptr> (vertices.size() * sizeof (Vertex)),
                      vertices.data(), GL_STREAM_DRAW);
        glDrawArrays (GL_TRIANGLES, 0, static_cast<GLsizei> (vertices.size()));
        glBindVertexArray (0);
        glBindBuffer (GL_ARRAY_BUFFER, 0);
    }

    vertices.clear(); // keeps capacity
}
} // namespace glitter::render
