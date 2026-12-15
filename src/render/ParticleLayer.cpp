#include "ParticleLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"
#include "core/KeyboardState.h"

#include <cmath>

namespace glitter::render
{
using namespace juce::gl;

namespace
{
// Physics, in logical pixels (multiplied by the DPI scale).
constexpr float gravityLogical = 430.0f;     // px/s², down
constexpr float dragPerSecond = 2.2f;
constexpr float burstSpeedMin = 90.0f;       // px/s at velocity 0
constexpr float burstSpeedMax = 600.0f;      // px/s at velocity 1
constexpr float streakSeconds = 0.06f;       // motion-blur length: how far a spark moves in this time
constexpr float emberGravityScale = -0.12f;  // embers float up

const char* const vertexShaderSource = R"(
attribute vec2 position;
attribute vec2 uv;
attribute vec4 colour;
uniform vec2 viewSize;
varying vec2 vUv;
varying vec4 vColour;

void main()
{
    vUv = uv;
    vColour = colour;
    gl_Position = vec4 (position.x / viewSize.x * 2.0 - 1.0,
                        1.0 - position.y / viewSize.y * 2.0,
                        0.0, 1.0);
}
)";

// Soft elliptical spot with a bright centre; alpha carries the brightness for additive blending.
const char* const fragmentShaderSource = R"(
varying vec2 vUv;
varying vec4 vColour;

void main()
{
    float d = clamp (length (vUv), 0.0, 1.0);
    float glow = (1.0 - d) * (1.0 - d);
    float core = clamp (1.0 - d * 2.5, 0.0, 1.0);
    vec3 rgb = mix (vColour.rgb, vec3 (1.0), core * 0.6);
    gl_FragColor = vec4 (rgb, vColour.a * (glow + core));
}
)";

const LayerRegistration registration { LayerType::of<ParticleLayer> ("particles", "Sparks") };
} // namespace

ParticleLayer::ParticleLayer()
{
    vertices.reserve (static_cast<size_t> (ParticleSystem::capacity) * 6);
}

ParamSpecs ParticleLayer::getParamSpecs()
{
    return { ParamSpec::number ("bursts", "Sparks per strike", 1.0f, 0.0f, 4.0f),
             ParamSpec::number ("embers", "Embers", 1.0f, 0.0f, 4.0f),
             ParamSpec::number ("speed", "Spark speed", 1.0f, 0.1f, 3.0f),
             ParamSpec::number ("spread", "Spread", 1.0f, 0.1f, 3.0f),
             ParamSpec::number ("gravity", "Gravity", 1.0f, -2.0f, 3.0f),
             ParamSpec::number ("size", "Size", 1.0f, 0.2f, 4.0f),
             ParamSpec::toggle ("flare", "Strike flare", true),
             ParamSpec::toggle ("burstsOn", "Sparks when a key is pressed", true),
             ParamSpec::toggle ("embersOn", "Embers while a key is held", true),
             ParamSpec::choice ("colourSource", "Spark colour", { "note", "custom" }, 0),
             ParamSpec::colour ("customColour", "Custom spark colour", { 1.0f, 0.7f, 0.3f, 1.0f }) };
}

void ParticleLayer::applyParams (const LayerParams& p)
{
    burstScale = p.getNumber ("bursts", 1.0f);
    emberScale = p.getNumber ("embers", 1.0f);
    speedScale = p.getNumber ("speed", 1.0f);
    spreadScale = p.getNumber ("spread", 1.0f);
    gravityScale = p.getNumber ("gravity", 1.0f);
    sizeScale = p.getNumber ("size", 1.0f);
    drawFlare = p.getToggle ("flare", true);
    burstsOn = p.getToggle ("burstsOn", true);
    embersOn = p.getToggle ("embersOn", true);
    customColour = p.getChoice ("colourSource", 0) == 1;
    ownColour = p.getColour ("customColour", ownColour);
}

void ParticleLayer::contextCreated (juce::OpenGLContext& context)
{
    shader = std::make_unique<juce::OpenGLShaderProgram> (context);

    if (! shader->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vertexShaderSource))
        || ! shader->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fragmentShaderSource))
        || ! shader->link())
    {
        DBG ("ParticleLayer shader error: " << shader->getLastError());
        jassertfalse;
        shader = nullptr;
        return;
    }

    viewSizeUniform = std::make_unique<juce::OpenGLShaderProgram::Uniform> (*shader, "viewSize");
    const juce::OpenGLShaderProgram::Attribute position (*shader, "position");
    const juce::OpenGLShaderProgram::Attribute uv (*shader, "uv");
    const juce::OpenGLShaderProgram::Attribute colour (*shader, "colour");

    glGenVertexArrays (1, &vao);
    glBindVertexArray (vao);
    glGenBuffers (1, &vbo);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);

    glEnableVertexAttribArray (position.attributeID);
    glVertexAttribPointer (position.attributeID, 2, GL_FLOAT, GL_FALSE, sizeof (Vertex),
                           reinterpret_cast<const void*> (offsetof (Vertex, x)));
    glEnableVertexAttribArray (uv.attributeID);
    glVertexAttribPointer (uv.attributeID, 2, GL_FLOAT, GL_FALSE, sizeof (Vertex),
                           reinterpret_cast<const void*> (offsetof (Vertex, u)));
    glEnableVertexAttribArray (colour.attributeID);
    glVertexAttribPointer (colour.attributeID, 4, GL_FLOAT, GL_FALSE, sizeof (Vertex),
                           reinterpret_cast<const void*> (offsetof (Vertex, r)));

    glBindVertexArray (0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);
}

void ParticleLayer::contextClosing()
{
    if (vbo != 0)  glDeleteBuffers (1, &vbo);
    if (vao != 0)  glDeleteVertexArrays (1, &vao);
    vbo = vao = 0;

    viewSizeUniform = nullptr;
    shader = nullptr;
}

void ParticleLayer::render (const FrameContext& frame)
{
    emit (frame);
    particles.update ((float) frame.deltaTime, gravityLogical * frame.scale * gravityScale, dragPerSecond);
    buildVertices (frame);
    draw (frame);
}

//==============================================================================
void ParticleLayer::emit (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const float amount = juce::jlimit (0.0f, 2.0f, frame.settings.particleAmount);
    const bool visible = ! layout.getBounds().isEmpty();

    for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
    {
        const auto& key = frame.keyboard.getKey (n);
        const auto idx = static_cast<size_t> (n);

        if (key.pressCount != seenPressCount[idx])
        {
            seenPressCount[idx] = key.pressCount;
            emberDebt[idx] = 0.0f;

            // Skip stale strikes, e.g. everything pressed while the window was hidden.
            if (visible && burstsOn && amount > 0.0f && frame.time - key.pressTime < 0.25)
                burst (n, key.velocity, frame);
        }

        using PedalDisplay = RenderSettings::PedalDisplay;
        const auto pedal = frame.settings.pedal;
        const bool pedalOnly = ! key.down;   // still sounding only because of the pedal

        if (! visible || ! embersOn || amount <= 0.0f || ! key.isSounding() || (pedalOnly && pedal == PedalDisplay::off))
            continue;

        // Embers: a steady rate per second while the note sounds, independent of frame rate.
        // PedalDisplay::lines: pedal-held notes shed fewer, dimmer embers in the sustained colour.
        const bool faint = pedalOnly && pedal == PedalDisplay::lines;
        const float perSecond = amount * emberScale * (2.5f + 8.0f * key.velocity) * (faint ? 0.4f : 1.0f);
        emberDebt[idx] += perSecond * (float) frame.deltaTime;

        while (emberDebt[idx] >= 1.0f)
        {
            emberDebt[idx] -= 1.0f;
            ember (n, key.velocity, faint, frame);
        }
    }
}

void ParticleLayer::burst (int note, float velocity, const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto key = layout.getKeyBounds (note);
    const float s = frame.scale;
    const float top = layout.getBounds().getY();
    const float amount = juce::jlimit (0.0f, 2.0f, frame.settings.particleAmount);
    const int count = juce::roundToInt (amount * burstScale * (6.0f + 40.0f * std::pow (velocity, 1.4f)));
    const float spread = juce::degreesToRadians (22.0f + 26.0f * velocity) * spreadScale;
    const auto& sparkColour = getColour (note, frame);
    const float speed = (burstSpeedMin + (burstSpeedMax - burstSpeedMin) * velocity) * s * speedScale;

    for (int i = 0; i < count; ++i)
    {
        // Most sparks go nearly straight up, a few fan out wide.
        const float a = spread * std::copysign (std::pow (random.nextFloat(), 1.5f), rand (-1.0f, 1.0f));
        const float v = speed * rand (0.3f, 1.0f);

        Particle p;
        p.x = key.getCentreX() + rand (-0.4f, 0.4f) * key.getWidth();
        p.y = top - rand (0.0f, 2.0f) * s;
        p.vx = v * std::sin (a);
        p.vy = -v * std::cos (a);
        p.life = rand (0.6f, 1.4f) * (0.8f + 0.4f * velocity);
        p.size = rand (1.7f, 3.0f) * (0.8f + 0.5f * velocity) * s * sizeScale;
        p.r = sparkColour.r;  p.g = sparkColour.g;  p.b = sparkColour.b;
        p.brightness = 0.6f + 0.4f * velocity;
        p.heat = rand (0.4f, 1.0f);

        if (! particles.spawn (p))
            return;
    }

    if (! drawFlare)
        return;

    // Impact flare: a short, wide, motionless flash where the key meets the trail.
    Particle flare;
    flare.x = key.getCentreX();
    flare.y = top;
    flare.life = 0.18f + 0.12f * velocity;
    flare.size = key.getWidth() * (0.8f + 0.6f * velocity);
    flare.r = sparkColour.r;  flare.g = sparkColour.g;  flare.b = sparkColour.b;
    flare.brightness = 0.35f + 0.45f * velocity;
    flare.heat = 1.0f;
    flare.gravityScale = 0.0f;
    particles.spawn (flare);
}

void ParticleLayer::ember (int note, float velocity, bool faint, const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto key = layout.getKeyBounds (note);
    const float s = frame.scale;
    const auto& c = faint ? frame.settings.theme.sustained : getColour (note, frame);

    Particle p;
    p.x = key.getCentreX() + rand (-0.3f, 0.3f) * key.getWidth();
    p.y = layout.getBounds().getY() - rand (0.0f, 4.0f) * s;
    p.vx = rand (-18.0f, 18.0f) * s;
    p.vy = -rand (50.0f, 120.0f) * s;
    p.life = rand (0.9f, 1.8f);
    p.size = rand (1.4f, 2.4f) * s * sizeScale;
    p.r = c.r;  p.g = c.g;  p.b = c.b;
    p.brightness = (0.35f + 0.35f * velocity) * (faint ? 0.7f : 1.0f);
    p.heat = rand (0.0f, 0.3f);
    p.gravityScale = emberGravityScale;
    particles.spawn (p);
}

//==============================================================================
void ParticleLayer::buildVertices (const FrameContext& frame)
{
    vertices.clear();   // keeps capacity

    const auto& hot = frame.settings.theme.hot;

    for (const auto& p : particles)
    {
        const float t = p.age / p.life;
        const float fadeIn = juce::jmin (1.0f, p.age / 0.03f);
        const float fadeOut = std::pow (1.0f - t, 1.2f);
        const float alpha = p.brightness * fadeIn * fadeOut;

        if (alpha <= 0.002f)
            continue;

        // White-hot at birth, cooling to the spark's own colour.
        const float cool = juce::jlimit (0.0f, 1.0f, t * 1.8f + (1.0f - p.heat) * 0.6f);
        const float r = hot.r + (p.r - hot.r) * cool;
        const float g = hot.g + (p.g - hot.g) * cool;
        const float b = hot.b + (p.b - hot.b) * cool;

        // Stretch along the motion: the faster, the longer the streak.
        const float speed = std::sqrt (p.vx * p.vx + p.vy * p.vy);
        float dx = 0.0f, dy = -1.0f;

        if (speed > 1.0e-3f)
        {
            dx = p.vx / speed;
            dy = p.vy / speed;
        }

        const float halfLength = p.size + speed * streakSeconds * 0.5f;
        const float halfWidth = p.size;
        const float px = -dy, py = dx;   // perpendicular

        // The head sits on the particle, the tail trails behind it.
        const float cx = p.x - dx * (halfLength - p.size);
        const float cy = p.y - dy * (halfLength - p.size);

        const auto corner = [&] (float along, float across) -> Vertex
        {
            return { cx + dx * halfLength * along + px * halfWidth * across,
                     cy + dy * halfLength * along + py * halfWidth * across,
                     across, along, r, g, b, alpha };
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
}

void ParticleLayer::draw (const FrameContext& frame)
{
    if (shader == nullptr || vertices.empty())
        return;

    glBlendFunc (GL_SRC_ALPHA, GL_ONE);   // additive

    shader->use();
    viewSizeUniform->set (frame.view.getWidth(), frame.view.getHeight());

    glBindVertexArray (vao);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);
    glBufferData (GL_ARRAY_BUFFER, static_cast<GLsizeiptr> (vertices.size() * sizeof (Vertex)),
                  vertices.data(), GL_STREAM_DRAW);
    glDrawArrays (GL_TRIANGLES, 0, static_cast<GLsizei> (vertices.size()));
    glBindVertexArray (0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);
}
} // namespace glitter::render
