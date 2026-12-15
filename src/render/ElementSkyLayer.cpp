#include "ElementSkyLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"
#include "core/KeyboardState.h"

#include <cmath>

namespace glitter::render
{
using namespace juce::gl;

namespace
{
const char* const fragmentBody = R"(
uniform float time;
uniform float style;
uniform vec3 cLow;
uniform vec3 cHigh;
uniform vec3 cAccent;
uniform float brightness;
uniform float scale;
uniform float energy;
uniform float flash;
uniform float flashX;
uniform float keyTop;
uniform float aspect;

vec3 heatSky (vec2 uv, vec2 p, float h)
{
    vec2 q = p * 3.0;
    float n = fbm (vec2 (q.x * 1.4, q.y * 1.8 + time * 0.7));
    float shimmer = fbm (vec2 (q.x * 3.5 + n * 1.8, q.y * 2.6 + time * 1.5));
    float glow = pow (h, 2.4);
    vec3 col = mix (cLow, cHigh, glow * (0.55 + 0.7 * shimmer));
    float columns = smoothstep (0.5, 0.85, fbm (vec2 (q.x * 2.2 + n, q.y * 0.6 + time * 0.45)));
    col += cAccent * columns * (0.05 + 0.15 * h) * (0.6 + energy);
    col += cAccent * pow (h, 7.0) * (0.25 + 0.55 * energy) * (0.5 + shimmer);
    return col;
}

vec3 causticSky (vec2 uv, vec2 p, float h)
{
    vec2 w = p * 4.6;
    float a1 = noise (w + vec2 (time * 0.21, time * 0.13));
    float a2 = noise (w * 1.37 + vec2 (-time * 0.17, time * 0.11) + 4.1);
    float b1 = noise (w * 2.1 + vec2 (time * 0.27, -time * 0.19) + 9.3);
    float b2 = noise (w * 2.6 + vec2 (-time * 0.23, -time * 0.15) + 1.7);
    float net = pow (clamp (1.0 - abs (a1 - a2) * 5.0, 0.0, 1.0), 5.0)
              + 0.6 * pow (clamp (1.0 - abs (b1 - b2) * 5.0, 0.0, 1.0), 6.0);
    vec3 col = mix (cHigh, cLow, smoothstep (0.0, 1.0, h));
    float depthFade = 1.0 - 0.65 * h;
    col += cAccent * net * 0.11 * depthFade * (0.7 + 0.6 * energy);
    float shafts = noise (vec2 (uv.x * 7.0 * aspect + uv.y * 2.2 + time * 0.08, time * 0.15));
    col += cAccent * pow (shafts, 3.0) * 0.12 * (1.0 - h);
    return col;
}

vec3 strataSky (vec2 uv, vec2 p, float h)
{
    float d = fbm (p * vec2 (1.6, 0.9) + vec2 (time * 0.01, 0.0));
    float layer = uv.y * 8.0 / scale + d * 2.6 + sin (p.x * 1.1) * 0.35;
    float band = fract (layer);
    float id = floor (layer);
    vec3 base = mix (cLow, cHigh, 0.25 + 0.75 * hash11 (id * 3.7 + 1.0));
    float seam = smoothstep (0.0, 0.05, band) * smoothstep (1.0, 0.95, band);
    float grain = noise (p * 140.0) * 0.22 + noise (p * 23.0) * 0.18;
    vec3 col = base * (0.45 + 0.55 * seam) * (0.78 + grain);
    col *= 0.45 + 0.75 * h;
    col += cAccent * pow (h, 5.0) * (0.12 + 0.35 * energy);
    return col;
}

vec3 windSky (vec2 uv, vec2 p, float h)
{
    vec2 s = vec2 (p.x * 0.7 - time * 0.55, p.y * 7.0);
    float streak = fbm (vec2 (s.x, s.y + fbm (s * 0.4) * 1.4));
    streak = smoothstep (0.5, 0.85, streak);
    vec2 s2 = vec2 (p.x * 1.6 - time * 1.4, p.y * 16.0 + 3.0);
    float fast = smoothstep (0.62, 0.9, fbm (vec2 (s2.x, s2.y + noise (s2 * 0.3) * 2.0)));
    vec3 col = mix (cHigh, cLow, smoothstep (0.0, 1.0, h));
    col += cAccent * (streak * 0.16 + fast * 0.1) * (0.7 + 0.6 * energy);
    return col;
}

vec3 frostSky (vec2 uv, vec2 p, float h)
{
    vec2 g = p * 11.0;
    vec2 cell = floor (g);
    vec2 f = fract (g);
    float d1 = 8.0, d2 = 8.0;
    vec2 nearest = vec2 (0.0);

    for (int j = -1; j <= 1; ++j)
    {
        for (int i = -1; i <= 1; ++i)
        {
            vec2 o = vec2 (float (i), float (j));
            vec2 r = o + hash22 (cell + o) - f;
            float d = dot (r, r);

            if (d < d1) { d2 = d1; d1 = d; nearest = cell + o; }
            else if (d < d2) { d2 = d; }
        }
    }

    float edge = 1.0 - smoothstep (0.0, 0.12, sqrt (d2) - sqrt (d1));
    vec2 c = (uv - 0.5) * vec2 (aspect, 1.0);
    float rim = length (c * vec2 (0.75, 1.25));
    float creep = smoothstep (0.35, 1.0, rim + (fbm (p * 2.5) - 0.5) * 0.35 + 0.08 * energy);
    vec3 col = mix (cHigh, cLow, smoothstep (0.0, 1.0, h) * 0.6 + 0.2);
    col += cAccent * edge * creep * 0.16;
    col += cAccent * creep * 0.06;
    float tw = pow (max (0.0, sin (time * 2.3 + hash12 (nearest) * 40.0)), 24.0);
    col += cAccent * tw * creep * (1.0 - smoothstep (0.0, 0.004, d1)) * 0.8;
    return col;
}

vec3 stormSky (vec2 uv, vec2 p, float h)
{
    vec2 c = p * vec2 (1.5, 2.4) + vec2 (time * 0.04, 0.0);
    float cl = fbm (c + vec2 (fbm (c + time * 0.03), fbm (c * 1.3 - time * 0.02)));
    float density = cl * (1.25 - 0.85 * h);
    vec3 col = mix (cLow, cHigh, smoothstep (0.15, 0.85, density));
    float dx = (uv.x - flashX) * aspect;
    float near = exp (-dx * dx * 2.5);
    col += cAccent * flash * (0.08 + 0.5 * smoothstep (0.3, 0.8, cl)) * (0.35 + 0.65 * near) * (1.0 - 0.6 * h);
    col += cAccent * energy * 0.05 * (1.0 - h);
    return col;
}

void main()
{
    vec2 uv = vUv;
    vec2 p = vec2 (uv.x * aspect, uv.y) / scale;
    float h = clamp (uv.y / max (keyTop, 0.01), 0.0, 1.0);
    vec3 col;

    if (style < 0.5)       col = heatSky (uv, p, h);
    else if (style < 1.5)  col = causticSky (uv, p, h);
    else if (style < 2.5)  col = strataSky (uv, p, h);
    else if (style < 3.5)  col = windSky (uv, p, h);
    else if (style < 4.5)  col = frostSky (uv, p, h);
    else                   col = stormSky (uv, p, h);

    // A touch of dither so dark gradients don't band.
    col += (hash12 (vPixel) - 0.5) / 255.0;
    gl_FragColor = vec4 (max (col * brightness, vec3 (0.0)), 1.0);
}
)";

const LayerRegistration registration { LayerType::of<ElementSkyLayer> ("elementSky", "Element sky") };
} // namespace

ElementSkyLayer::ElementSkyLayer() = default;

ParamSpecs ElementSkyLayer::getParamSpecs()
{
    return { ParamSpec::choice ("style", "Style", { "heat", "caustics", "strata", "wind", "frost", "storm" }, heat),
             ParamSpec::colour ("low", "Dark colour", { 0.03f, 0.01f, 0.01f, 1.0f }),
             ParamSpec::colour ("high", "Light colour", { 0.24f, 0.06f, 0.02f, 1.0f }),
             ParamSpec::colour ("accent", "Accent", { 1.0f, 0.38f, 0.08f, 1.0f }),
             ParamSpec::number ("brightness", "Brightness", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("speed", "Animation speed", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("scale", "Pattern size", 1.0f, 0.25f, 4.0f),
             ParamSpec::number ("react", "Reacts to playing", 1.0f, 0.0f, 2.0f) };
}

void ElementSkyLayer::applyParams (const LayerParams& p)
{
    style = p.getChoice ("style", heat);
    low = p.getColour ("low");
    high = p.getColour ("high");
    accent = p.getColour ("accent");
    brightness = p.getNumber ("brightness", 1.0f);
    speed = p.getNumber ("speed", 1.0f);
    scale = p.getNumber ("scale", 1.0f);
    react = p.getNumber ("react", 1.0f);
}

void ElementSkyLayer::contextCreated (juce::OpenGLContext& context)
{
    if (! batch.create (context, fragmentBody, "ElementSkyLayer"))
        return;

    auto* program = batch.getProgram();
    uTime = makeUniform (program, "time");
    uStyle = makeUniform (program, "style");
    uLow = makeUniform (program, "cLow");
    uHigh = makeUniform (program, "cHigh");
    uAccent = makeUniform (program, "cAccent");
    uBrightness = makeUniform (program, "brightness");
    uScale = makeUniform (program, "scale");
    uEnergy = makeUniform (program, "energy");
    uFlash = makeUniform (program, "flash");
    uFlashX = makeUniform (program, "flashX");
    uKeyTop = makeUniform (program, "keyTop");
    uAspect = makeUniform (program, "aspect");
}

void ElementSkyLayer::contextClosing()
{
    for (auto* u : { &uTime, &uStyle, &uLow, &uHigh, &uAccent, &uBrightness, &uScale, &uEnergy, &uFlash,
                     &uFlashX, &uKeyTop, &uAspect })
        *u = nullptr;

    batch.release();
}

void ElementSkyLayer::listen (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto dt = (float) frame.deltaTime;
    const auto width = juce::jmax (1.0f, frame.view.getWidth());

    energy *= std::exp (-1.1f * dt);
    flash *= std::exp (-7.0f * dt);

    for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
    {
        const auto& key = frame.keyboard.getKey (n);
        const auto idx = static_cast<size_t> (n);

        if (key.pressCount == seenPressCount[idx])
            continue;

        seenPressCount[idx] = key.pressCount;

        if (frame.time - key.pressTime > 0.25)   // stale (e.g. window was hidden)
            continue;

        energy = juce::jmin (1.6f, energy + key.velocity * 0.22f * react);

        // Storm: a hard strike lights the clouds over its key.
        const auto strength = juce::jlimit (0.0f, 1.2f, (key.velocity - 0.55f) * 2.4f * react);

        if (strength > flash * 0.7f)
        {
            flash = juce::jmax (flash, strength);
            flashX = layout.getKeyCentreX (n) / width;
        }
    }
}

void ElementSkyLayer::render (const FrameContext& frame)
{
    listen (frame);
    clock += frame.deltaTime * speed;

    if (! batch.isReady())
        return;

    const auto& view = frame.view;
    const auto keyTop = frame.layout.getBounds().isEmpty() ? 1.0f
                                                          : frame.layout.getBounds().getY() / juce::jmax (1.0f, view.getHeight());

    batch.addRect (view, 0.0f, 0.0f, 1.0f, 1.0f, { 1.0f, 1.0f, 1.0f, 1.0f }, {});

    glBlendFunc (GL_ONE, GL_ZERO);   // opaque: this is the backdrop

    if (! batch.use (view.getWidth(), view.getHeight()))
    {
        batch.clear();
        return;
    }

    uTime->set ((GLfloat) std::fmod (clock, 1000.0));
    uStyle->set ((GLfloat) style);
    uLow->set (low.r, low.g, low.b);
    uHigh->set (high.r, high.g, high.b);
    uAccent->set (accent.r, accent.g, accent.b);
    uBrightness->set (brightness);
    uScale->set (scale);
    uEnergy->set (energy);
    uFlash->set (flash);
    uFlashX->set (flashX);
    uKeyTop->set (keyTop);
    uAspect->set (view.getWidth() / juce::jmax (1.0f, view.getHeight()));
    batch.draw();
}
} // namespace glitter::render
