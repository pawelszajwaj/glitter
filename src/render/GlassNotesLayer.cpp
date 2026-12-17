#include "GlassNotesLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"
#include "core/KeyboardState.h"

#include <cmath>

namespace glitter::render
{
using namespace juce::gl;

namespace
{
const LayerRegistration registration { LayerType::of<GlassNotesLayer> ("glassNotes", "Glass notes") };

constexpr float blackKeyNoteWidth = 0.8f;   // a black key's note, relative to a white key's
constexpr float haloPixels = 7.0f;          // logical pixels per unit of `halo`
constexpr float haloStrength = 0.45f;       // halo brightness next to the rim, relative to the rim
constexpr float stemBrightness = 0.5f;      // lines: brightness of the stem
constexpr float highlightPeriod = 260.0f;   // facets: logical pixels risen per highlight sweep

const char* const vertexShaderSource = R"(
attribute vec2 position;
attribute vec2 local;
attribute vec2 halfSize;
attribute vec4 colour;
attribute vec4 shape;
attribute vec4 levels;
attribute vec2 extra;
uniform vec2 viewSize;
varying vec2 vLocal;
varying vec2 vHalf;
varying vec4 vColour;
varying vec4 vShape;
varying vec4 vLevels;
varying vec2 vExtra;
varying float vScreenY;

void main()
{
    vLocal = local;
    vHalf = halfSize;
    vColour = colour;
    vShape = shape;
    vLevels = levels;
    vExtra = extra;
    vScreenY = position.y;
    gl_Position = vec4 (position.x / viewSize.x * 2.0 - 1.0,
                        1.0 - position.y / viewSize.y * 2.0,
                        0.0, 1.0);
}
)";

// shape  = corner radius, rim width, halo size, pedal split (local y)
// levels = rim, fill, halo, facets (0/1)
// extra  = facet highlight position (local, along y + 0.6 x), pedal-part brightness
const char* const fragmentShaderSource = R"(
varying vec2 vLocal;
varying vec2 vHalf;
varying vec4 vColour;
varying vec4 vShape;
varying vec4 vLevels;
varying vec2 vExtra;
varying float vScreenY;
uniform float fadeStart;

void main()
{
    float radius = vShape.x;
    float rimWidth = vShape.y;
    float haloSize = vShape.z;

    // Signed distance to the rounded rectangle (negative inside).
    vec2 q = abs (vLocal) - vHalf + radius;
    float d = length (max (q, 0.0)) + min (max (q.x, q.y), 0.0) - radius;
    float inside = clamp (0.5 - d, 0.0, 1.0);
    float depth = max (-d, 0.0);

    // Glass: a bright thin rim, a dim middle that catches a little light just inside the rim.
    float onRim = 1.0 - smoothstep (rimWidth - 0.5, rimWidth + 0.5, depth);
    float sheen = exp (-depth / (rimWidth * 3.0 + 1.0));
    float body = vLevels.y * (1.0 + 0.6 * sheen);
    float rim = vLevels.x;

    if (vLevels.w > 0.5)
    {
        // Facets: a bevel band around the edge, shaded by which way it faces.
        vec2 s = vec2 (vLocal.x < 0.0 ? -1.0 : 1.0, vLocal.y < 0.0 ? -1.0 : 1.0);
        vec2 n = (q.x > 0.0 && q.y > 0.0) ? normalize (q) * s
                                          : (q.x > q.y ? vec2 (s.x, 0.0) : vec2 (0.0, s.y));
        float shade = 1.0 + 0.9 * max (-n.y, 0.0) - 0.5 * max (n.y, 0.0) - 0.45 * abs (n.x) - 0.12 * n.x;
        float bevel = min (vHalf.x, vHalf.y) * 0.42;
        float onBevel = 1.0 - smoothstep (bevel - 0.75, bevel + 0.75, depth);
        body = vLevels.y * mix (0.8, shade, onBevel);

        // A soft highlight that slides across the note as it rises.
        float k = vLocal.y + 0.6 * vLocal.x;
        float w = max (vHalf.x * 0.45, 1.0);
        float glint = exp (-((k - vExtra.x) * (k - vExtra.x)) / (w * w));
        body += glint * rim * 0.45;
        rim *= 1.0 + 0.6 * glint;
    }

    float level = mix (body, rim, onRim) * inside;
    // Halo: soft falloff, eased to exactly 0 at the quad's edge (4 halo sizes out), so the quad
    // never shows as a faint rectangle (bloom would bring that out).
    float away = max (d, 0.0) / max (haloSize, 0.001);
    float tail = 1.0 - clamp (away * 0.25, 0.0, 1.0);
    float halo = haloSize > 0.0 ? vLevels.z * exp (-away) * tail * tail * (1.0 - inside) : 0.0;
    float pedal = mix (1.0, vExtra.y, smoothstep (vShape.w - 1.5, vShape.w + 1.5, vLocal.y));
    float fade = fadeStart > 0.0 ? smoothstep (0.0, fadeStart, vScreenY) : 1.0;

    vec3 rgb = vColour.rgb * ((level + halo) * pedal * vColour.a * fade);

    // Keep the hue: past full brightness the whole colour is scaled down, never clipped to white.
    float peak = max (rgb.r, max (rgb.g, rgb.b));

    if (peak > 1.0)
        rgb /= peak;

    gl_FragColor = vec4 (rgb, 1.0);
}
)";
} // namespace

GlassNotesLayer::GlassNotesLayer()
{
    vertices.reserve (static_cast<size_t> (maxPills) * 6);
}

ParamSpecs GlassNotesLayer::getParamSpecs()
{
    return { ParamSpec::number ("width", "Width (part of a key)", 0.7f, 0.3f, 1.2f),
             ParamSpec::number ("corner", "Corner roundness", 0.35f, 0.0f, 1.0f),
             ParamSpec::number ("rim", "Edge brightness", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("rimWidth", "Edge thickness (px)", 1.5f, 0.5f, 4.0f),
             ParamSpec::number ("fill", "Middle brightness", 0.3f, 0.0f, 1.0f),
             ParamSpec::number ("halo", "Halo size", 0.6f, 0.0f, 3.0f),
             ParamSpec::toggle ("facets", "Cut-gem facets", false),
             ParamSpec::number ("react", "Follows the music (0 = steady)", 0.0f, 0.0f, 2.0f),
             ParamSpec::number ("fadeZone", "Fade zone at the top", 0.4f, 0.0f, 1.0f),
             ParamSpec::number ("growTime", "Grow-in time (s)", 0.08f, 0.0f, 0.5f),
             ParamSpec::number ("fadeTime", "Fade-out time (s)", 1.2f, 0.2f, 4.0f),
             ParamSpec::toggle ("noFade", "Stay bright to the top", false),
             ParamSpec::choice ("pedal", "Pedal-held part", { "app", "held", "full", "lines", "off" }, 0),
             ParamSpec::number ("velocitySize", "Velocity -> width", 1.0f, 0.0f, 1.0f),
             ParamSpec::number ("velocityBrightness", "Velocity -> brightness", 1.0f, 0.0f, 1.0f) };
}

void GlassNotesLayer::applyParams (const LayerParams& p)
{
    width = p.getNumber ("width", 0.7f);
    corner = p.getNumber ("corner", 0.35f);
    rim = p.getNumber ("rim", 1.0f);
    rimWidth = p.getNumber ("rimWidth", 1.5f);
    fill = p.getNumber ("fill", 0.3f);
    halo = p.getNumber ("halo", 0.6f);
    facets = p.getToggle ("facets", false);
    react = p.getNumber ("react", 0.0f);
    fadeZone = p.getNumber ("fadeZone", 0.4f);
    growTime = p.getNumber ("growTime", 0.08f);
    fadeTime = p.getNumber ("fadeTime", 1.2f);
    noFade = p.getToggle ("noFade", false);
    pedalMode = static_cast<GlassNoteShape::PedalMode> (juce::jlimit (0, 4, p.getChoice ("pedal", 0)));
    velocitySize = p.getNumber ("velocitySize", 1.0f);
    velocityBrightness = p.getNumber ("velocityBrightness", 1.0f);
}

void GlassNotesLayer::contextCreated (juce::OpenGLContext& context)
{
    shader = std::make_unique<juce::OpenGLShaderProgram> (context);

    if (! shader->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vertexShaderSource))
        || ! shader->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fragmentShaderSource))
        || ! shader->link())
    {
        DBG ("GlassNotesLayer shader error: " << shader->getLastError());
        jassertfalse;
        shader = nullptr;
        return;
    }

    viewSizeUniform = std::make_unique<juce::OpenGLShaderProgram::Uniform> (*shader, "viewSize");
    fadeStartUniform = std::make_unique<juce::OpenGLShaderProgram::Uniform> (*shader, "fadeStart");

    glGenVertexArrays (1, &vao);
    glBindVertexArray (vao);
    glGenBuffers (1, &vbo);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);

    const auto attrib = [this] (const char* name, GLint size, size_t offset)
    {
        const juce::OpenGLShaderProgram::Attribute a (*shader, name);

        if (a.attributeID == (GLuint) -1)
            return;

        glEnableVertexAttribArray (a.attributeID);
        glVertexAttribPointer (a.attributeID, size, GL_FLOAT, GL_FALSE, sizeof (Vertex), reinterpret_cast<const void*> (offset));
    };

    attrib ("position", 2, offsetof (Vertex, x));
    attrib ("local", 2, offsetof (Vertex, lx));
    attrib ("halfSize", 2, offsetof (Vertex, hx));
    attrib ("colour", 4, offsetof (Vertex, r));
    attrib ("shape", 4, offsetof (Vertex, radius));
    attrib ("levels", 4, offsetof (Vertex, rim));
    attrib ("extra", 2, offsetof (Vertex, band));

    glBindVertexArray (0);
    glBindBuffer (GL_ARRAY_BUFFER, 0);
}

void GlassNotesLayer::contextClosing()
{
    if (vbo != 0)  glDeleteBuffers (1, &vbo);
    if (vao != 0)  glDeleteVertexArrays (1, &vao);
    vbo = vao = 0;

    viewSizeUniform = nullptr;
    fadeStartUniform = nullptr;
    shader = nullptr;
}

void GlassNotesLayer::recordStrikes (const FrameContext& frame)
{
    const auto& layout = frame.layout;

    for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
    {
        const auto& key = frame.keyboard.getKey (n);
        const auto idx = static_cast<size_t> (n);

        if (key.pressCount != seenPressCount[idx])
        {
            seenPressCount[idx] = key.pressCount;
            // NoteTrailTracker starts this strike's trail at key.pressTime: that is the strike's id.
            colours->record (n, key.pressTime, frame.noteColours[idx]);
        }
    }
}

void GlassNotesLayer::render (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto area = layout.getBounds();

    recordStrikes (frame);
    tracker.update (frame.keyboard, layout.getLowestNote(), layout.getHighestNote());

    if (area.isEmpty() || area.getY() <= 0.0f)
        return;

    const auto s = frame.scale;
    GlassNoteShape::Params params;
    params.width = width;
    params.growTime = growTime;
    params.fadeTime = fadeTime;
    params.noFade = noFade;
    params.velocitySize = velocitySize;
    params.velocityBrightness = velocityBrightness;

    // V-018: the setup can decide how the pedal-held part looks; "app" follows the app setting.
    const auto pedalLook = GlassNoteShape::resolvePedal (pedalMode, frame.settings.pedal);
    params.pedal = pedalLook.display;

    GlassNoteShape::Geometry g;
    g.keyTop = area.getY();
    g.pixelsPerSecond = juce::jmax (1.0f, frame.settings.noteSpeed * s);
    g.now = frame.time;

    const auto haloSize = halo * haloPixels * s;
    tracker.removeEndedBefore (GlassNoteShape::removeBefore (params, g, haloSize * 4.0f + 4.0f * s));

    // V-013: rim and halo lift a little in loud passages, dim a little in quiet ones.
    const auto lift = juce::jmax (0.2f, 1.0f + react * (0.6f * frame.loudness - 0.2f));
    const auto rimLevel = rim * lift;
    const auto haloLevel = rim * haloStrength * lift;
    const auto period = highlightPeriod * s;

    for (const auto& trail : tracker)
    {
        const auto key = layout.getKeyBounds (trail.note);

        if (key.isEmpty())
            continue;

        g.keyWidth = layout.getWhiteKeyWidth() * (KeyboardLayout::isBlackKey (trail.note) ? blackKeyNoteWidth : 1.0f);
        const auto pill = GlassNoteShape::compute (trail, params, g);

        if (! pill.visible)
            continue;

        const auto colour = colours->find (trail.note, trail.start, frame.noteColours[static_cast<size_t> (trail.note)]);
        const auto risen = g.keyTop - pill.top;
        const auto phase = risen / period - std::floor (risen / period);
        const auto hx = pill.width * 0.5f, hy = (pill.bottom - pill.top) * 0.5f;
        const auto band = (1.0f - 2.0f * phase) * (hy + 1.1f * hx);

        addPill ({ key.getCentreX(), pill.top, pill.bottom, pill.width, colour.withAlpha (pill.brightness),
                   pill.pedalFrom, pedalLook.dim, band },
                 s, rimLevel, haloLevel);

        if (pill.hasStem)
            addPill ({ key.getCentreX(), pill.stemTop, pill.stemBottom, pill.stemWidth,
                       colour.withAlpha (pill.brightness * stemBrightness), pill.stemBottom + 1.0e4f, 1.0f, 1.0e4f },
                     s, rimLevel, haloLevel);
    }

    flush (frame, g.keyTop * fadeZone);
}

void GlassNotesLayer::addPill (const Pill& p, float scale, float rimLevel, float haloLevel)
{
    if (p.colour.a <= 0.002f || p.width <= 0.0f || p.bottom <= p.top
        || vertices.size() + 6 > static_cast<size_t> (maxPills) * 6)
        return;

    const auto hx = p.width * 0.5f, hy = (p.bottom - p.top) * 0.5f;
    const auto cy = p.top + hy;
    const auto radius = juce::jmin (corner * p.width, hx, hy);
    const auto haloSize = halo * haloPixels * scale;
    const auto margin = haloSize * 4.0f + 1.5f * scale;
    const auto ex = hx + margin, ey = hy + margin;

    const auto vertexAt = [&] (float sx, float sy) -> Vertex
    {
        return { p.cx + sx * ex, cy + sy * ey,
                 sx * ex, sy * ey,
                 hx, hy,
                 p.colour.r, p.colour.g, p.colour.b, p.colour.a,
                 radius, rimWidth * scale, haloSize, p.pedalFrom - cy,
                 rimLevel, fill, haloLevel, facets ? 1.0f : 0.0f,
                 p.band, p.pedalDim };
    };

    const auto v00 = vertexAt (-1.0f, -1.0f), v10 = vertexAt (1.0f, -1.0f);
    const auto v01 = vertexAt (-1.0f, 1.0f),  v11 = vertexAt (1.0f, 1.0f);

    vertices.push_back (v00);
    vertices.push_back (v10);
    vertices.push_back (v01);
    vertices.push_back (v10);
    vertices.push_back (v11);
    vertices.push_back (v01);
}

void GlassNotesLayer::flush (const FrameContext& frame, float fadeStart)
{
    if (shader == nullptr || vertices.empty())
    {
        vertices.clear();
        return;
    }

    glBlendFunc (GL_SRC_ALPHA, GL_ONE);   // additive: light adds up

    shader->use();
    viewSizeUniform->set (frame.view.getWidth(), frame.view.getHeight());
    fadeStartUniform->set (fadeStart);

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
