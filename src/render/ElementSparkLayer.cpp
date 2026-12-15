#include "ElementSparkLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"
#include "core/KeyboardState.h"

#include <cmath>

namespace glitter::render
{
using namespace juce::gl;

namespace
{
constexpr float gravityLogical = 430.0f;   // px/s², down, at gravity 1

// uv: -1..1 across (u) and along (v) the sprite. params.x: sprite kind.
const char* const fragmentBody = R"(
uniform vec3 hot;

void main()
{
    vec2 uv = vUv;
    float kind = vParams.x;
    float d = length (uv);
    vec3 rgb = vColour.rgb;
    float a;

    if (kind < 0.5)            // streak: soft spot with a white core
    {
        float dd = clamp (d, 0.0, 1.0);
        float core = clamp (1.0 - dd * 2.5, 0.0, 1.0);
        rgb = mix (rgb, vec3 (1.0), core * 0.6);
        a = (1.0 - dd) * (1.0 - dd) + core;
    }
    else if (kind < 1.5)       // bubble: thin bright ring, faint fill, a highlight
    {
        float ring = exp (-pow ((d - 0.78) * 8.0, 2.0));
        float fill = 0.1 * (1.0 - smoothstep (0.7, 0.85, d));
        float hl = exp (-pow (length (uv - vec2 (-0.32, -0.36)) * 6.0, 2.0));
        rgb = mix (rgb, hot, hl * 0.8 + ring * 0.2);
        a = ring * 0.85 + fill + hl;
    }
    else if (kind < 2.5)       // shard: an irregular faceted stone
    {
        float e = abs (uv.x) * (1.0 + 0.25 * uv.y) + abs (uv.y) * 0.62;
        float inside = 1.0 - smoothstep (0.86, 1.0, e);
        float shade = uv.x + uv.y * 0.4 < 0.0 ? 1.0 : 0.55;
        shade += (1.0 - smoothstep (0.6, 0.86, e)) * 0.15;
        rgb *= shade;
        a = inside;
    }
    else if (kind < 3.5)       // flake: six thin arms and a bright centre
    {
        float ang = atan (uv.y, uv.x);
        float arms = pow (abs (cos (ang * 3.0)), 60.0) * (1.0 - smoothstep (0.2, 1.0, d));
        float side = pow (abs (cos (ang * 3.0 + 1.5708)), 80.0) * (1.0 - smoothstep (0.1, 0.45, d)) * 0.6;
        float centre = exp (-d * d * 30.0);
        rgb = mix (rgb, hot, centre * 0.8);
        a = arms + side + centre * 1.2;
    }
    else                       // puff: wide soft cloud
    {
        float n = noise (uv * 2.5 + vParams.y * 10.0);
        a = exp (-d * d * 2.6) * (0.6 + 0.6 * n);
    }

    gl_FragColor = vec4 (rgb, vColour.a * a);
}
)";

const LayerRegistration registration { LayerType::of<ElementSparkLayer> ("elementSparks", "Element sparks") };
} // namespace

ElementSparkLayer::ElementSparkLayer() = default;

ParamSpecs ElementSparkLayer::getParamSpecs()
{
    return { ParamSpec::choice ("style", "Style", { "embers", "bubbles", "dust", "gust", "glints", "arcs" }, embers),
             ParamSpec::number ("amount", "Amount", 1.0f, 0.0f, 4.0f),
             ParamSpec::number ("size", "Size", 1.0f, 0.2f, 4.0f),
             ParamSpec::number ("speed", "Speed", 1.0f, 0.1f, 3.0f),
             ParamSpec::number ("gravity", "Gravity", 1.0f, -2.0f, 3.0f),
             ParamSpec::number ("wind", "Wind", 1.0f, -3.0f, 3.0f),
             ParamSpec::number ("life", "Life", 1.0f, 0.2f, 3.0f),
             ParamSpec::toggle ("held", "Shed while held", true),
             ParamSpec::colour ("tint", "Tint", { 1.0f, 1.0f, 1.0f, 1.0f }),
             ParamSpec::number ("tintAmount", "Tint amount", 0.0f, 0.0f, 1.0f) };
}

void ElementSparkLayer::applyParams (const LayerParams& p)
{
    style = p.getChoice ("style", embers);
    amountScale = p.getNumber ("amount", 1.0f);
    sizeScale = p.getNumber ("size", 1.0f);
    speedScale = p.getNumber ("speed", 1.0f);
    gravityScale = p.getNumber ("gravity", 1.0f);
    windScale = p.getNumber ("wind", 1.0f);
    lifeScale = p.getNumber ("life", 1.0f);
    shedWhileHeld = p.getToggle ("held", true);
    tint = p.getColour ("tint");
    tintAmount = p.getNumber ("tintAmount", 0.0f);
}

void ElementSparkLayer::contextCreated (juce::OpenGLContext& context)
{
    if (batch.create (context, fragmentBody, "ElementSparkLayer"))
        uHot = makeUniform (batch.getProgram(), "hot");
}

void ElementSparkLayer::contextClosing()
{
    uHot = nullptr;
    batch.release();
}

WindField ElementSparkLayer::getWind (const FrameContext& frame) const noexcept
{
    const float s = frame.scale;
    WindField w;
    w.bandHeight = 90.0f * s;

    switch (style)
    {
        case embers:  w.strength = 35.0f * s;  w.variation = 2.2f; break;   // wavering hot air
        case bubbles: w.strength = 12.0f * s;  w.variation = 2.5f; break;
        case dust:    w.strength = 18.0f * s;  w.variation = 1.0f; break;
        case gust:    w.strength = 260.0f * s; w.variation = 0.9f; break;
        case glints:  w.strength = 22.0f * s;  w.variation = 2.0f; break;
        case arcs:    w.strength = 0.0f;       w.variation = 0.0f; break;
        default: break;
    }

    w.strength *= windScale;
    return w;
}

float ElementSparkLayer::getDrag() const noexcept
{
    switch (style)
    {
        case embers:  return 1.3f;
        case bubbles: return 1.7f;
        case dust:    return 0.7f;
        case gust:    return 1.5f;
        case glints:  return 2.4f;
        case arcs:    return 3.2f;
        default:      break;
    }

    return 1.5f;
}

Rgba ElementSparkLayer::colourFor (int note, const FrameContext& frame) const noexcept
{
    return frame.noteColours[static_cast<size_t> (note)].interpolatedWith (tint, tintAmount);
}

void ElementSparkLayer::render (const FrameContext& frame)
{
    emit (frame);
    particles.update ((float) frame.deltaTime, frame.time, gravityLogical * frame.scale * gravityScale, getDrag(),
                      getWind (frame));
    buildQuads (frame);

    if (batch.isEmpty() || ! batch.use (frame.view.getWidth(), frame.view.getHeight()))
    {
        batch.clear();
        return;
    }

    if (style == dust)
        glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);   // solid grit and dust
    else
        glBlendFunc (GL_SRC_ALPHA, GL_ONE);                   // light

    const auto& hot = frame.settings.theme.hot;
    uHot->set (hot.r, hot.g, hot.b);
    batch.draw();
}

//==============================================================================
void ElementSparkLayer::emit (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const float amount = juce::jlimit (0.0f, 2.0f, frame.settings.particleAmount) * amountScale;
    const bool visible = ! layout.getBounds().isEmpty();

    for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
    {
        const auto& key = frame.keyboard.getKey (n);
        const auto idx = static_cast<size_t> (n);

        if (key.pressCount != seenPressCount[idx])
        {
            seenPressCount[idx] = key.pressCount;
            heldDebt[idx] = 0.0f;

            if (visible && amount > 0.0f && frame.time - key.pressTime < 0.25)
                burst (n, key.velocity, frame);
        }

        using PedalDisplay = RenderSettings::PedalDisplay;
        const auto pedal = frame.settings.pedal;
        const bool pedalOnly = ! key.down;

        if (! shedWhileHeld || ! visible || amount <= 0.0f || ! key.isSounding()
            || (pedalOnly && pedal == PedalDisplay::off))
            continue;

        const bool faint = pedalOnly && pedal == PedalDisplay::lines;
        float base = 0.0f;

        switch (style)
        {
            case embers:  base = 3.0f + 10.0f * key.velocity; break;
            case bubbles: base = 1.5f + 4.5f * key.velocity;  break;
            case dust:    base = 2.0f + 6.0f * key.velocity;  break;
            case gust:    base = 2.5f + 7.0f * key.velocity;  break;
            case glints:  base = 1.5f + 4.0f * key.velocity;  break;
            case arcs:    base = 4.0f + 12.0f * key.velocity; break;
            default: break;
        }

        heldDebt[idx] += amount * base * (faint ? 0.4f : 1.0f) * (float) frame.deltaTime;

        while (heldDebt[idx] >= 1.0f)
        {
            heldDebt[idx] -= 1.0f;
            shed (n, key.velocity, faint, frame);
        }
    }
}

void ElementSparkLayer::burst (int note, float velocity, const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto key = layout.getKeyBounds (note);
    const float s = frame.scale;
    const float top = layout.getBounds().getY();
    const float amount = juce::jlimit (0.0f, 2.0f, frame.settings.particleAmount) * amountScale;
    const float kw = key.getWidth();
    const float cx = key.getCentreX();
    const auto c = colourFor (note, frame);
    const float v = velocity;
    const float sp = s * speedScale;

    const auto count = [&] (float lo, float hi) { return juce::roundToInt (amount * (lo + hi * std::pow (v, 1.3f))); };

    ElementParticle p;
    p.r = c.r;  p.g = c.g;  p.b = c.b;

    const auto spawn = [&]
    {
        p.life *= lifeScale;
        p.size *= sizeScale;
        p.phase = rand (0.0f, 6.2832f);
        return particles.spawn (p);
    };

    switch (style)
    {
        case embers:
            for (int i = 0, n = count (8.0f, 30.0f); i < n; ++i)
            {
                p.kind = streak;
                p.x = cx + rand (-0.45f, 0.45f) * kw;
                p.y = top - rand (0.0f, 3.0f) * s;
                p.vx = rand (-70.0f, 70.0f) * sp;
                p.vy = -rand (90.0f, 380.0f) * (0.5f + v) * sp;
                p.life = rand (1.0f, 2.6f);
                p.size = rand (1.4f, 2.6f) * (0.8f + 0.5f * v) * s;
                p.brightness = 0.55f + 0.45f * v;
                p.heat = rand (0.5f, 1.0f);
                p.gravityScale = -0.35f;
                p.windScale = 1.0f;
                p.spin = 0.0f;
                if (! spawn()) return;
            }
            break;

        case bubbles:
            for (int i = 0, n = count (5.0f, 18.0f); i < n; ++i)
            {
                p.kind = bubble;
                p.x = cx + rand (-0.5f, 0.5f) * kw;
                p.y = top - rand (0.0f, 10.0f) * s;
                p.vx = rand (-25.0f, 25.0f) * sp;
                p.vy = -rand (40.0f, 170.0f) * (0.6f + 0.8f * v) * sp;
                p.life = rand (2.0f, 4.0f);
                p.size = rand (2.5f, 7.0f) * (0.7f + 0.6f * v) * s;
                p.brightness = 0.45f + 0.4f * v;
                p.heat = 0.0f;
                p.gravityScale = -0.28f;
                p.windScale = 1.0f;
                if (! spawn()) return;
            }

            for (int i = 0, n = count (3.0f, 10.0f); i < n; ++i)   // splash droplets
            {
                p.kind = streak;
                p.x = cx + rand (-0.3f, 0.3f) * kw;
                p.y = top - rand (0.0f, 3.0f) * s;
                p.vx = rand (-110.0f, 110.0f) * sp;
                p.vy = -rand (200.0f, 460.0f) * (0.5f + v) * sp;
                p.life = rand (0.6f, 1.1f);
                p.size = rand (1.2f, 2.0f) * s;
                p.brightness = 0.5f + 0.4f * v;
                p.heat = 0.6f;
                p.gravityScale = 1.4f;
                p.windScale = 0.0f;
                if (! spawn()) return;
            }
            break;

        case dust:
            for (int i = 0, n = count (4.0f, 14.0f); i < n; ++i)   // shards
            {
                p.kind = shard;
                p.x = cx + rand (-0.4f, 0.4f) * kw;
                p.y = top - rand (0.0f, 3.0f) * s;
                p.vx = rand (-150.0f, 150.0f) * (0.5f + v) * sp;
                p.vy = -rand (160.0f, 430.0f) * (0.5f + v) * sp;
                p.life = rand (1.2f, 2.0f);
                p.size = rand (3.0f, 7.0f) * (0.8f + 0.6f * v) * s;
                p.brightness = 0.95f;
                p.heat = 0.0f;
                p.gravityScale = 1.5f;
                p.windScale = 0.2f;
                p.angle = rand (0.0f, 6.2832f);
                p.spin = rand (-9.0f, 9.0f);
                if (! spawn()) return;
            }

            for (int i = 0, n = count (3.0f, 6.0f); i < n; ++i)   // dust puffs
            {
                p.kind = puff;
                p.x = cx + rand (-0.6f, 0.6f) * kw;
                p.y = top - rand (2.0f, 14.0f) * s;
                p.vx = rand (-70.0f, 70.0f) * sp;
                p.vy = -rand (10.0f, 60.0f) * sp;
                p.life = rand (1.2f, 2.4f);
                p.size = rand (14.0f, 30.0f) * (0.6f + v) * s;
                p.brightness = 0.22f + 0.15f * v;
                p.heat = 0.0f;
                p.gravityScale = -0.04f;
                p.windScale = 1.0f;
                p.angle = rand (0.0f, 6.2832f);
                p.spin = rand (-0.6f, 0.6f);
                if (! spawn()) return;
            }
            p.spin = 0.0f;
            break;

        case gust:
            for (int i = 0, n = count (6.0f, 24.0f); i < n; ++i)
            {
                p.kind = streak;
                p.x = cx + rand (-0.4f, 0.4f) * kw;
                p.y = top - rand (0.0f, 3.0f) * s;
                p.vx = rand (-40.0f, 40.0f) * sp;
                p.vy = -rand (120.0f, 380.0f) * (0.5f + v) * sp;
                p.life = rand (1.3f, 2.6f);
                p.size = rand (1.2f, 2.2f) * (0.8f + 0.4f * v) * s;
                p.brightness = 0.45f + 0.45f * v;
                p.heat = rand (0.2f, 0.6f);
                p.gravityScale = -0.05f;
                p.windScale = rand (0.6f, 1.2f);
                if (! spawn()) return;
            }
            break;

        case glints:
            for (int i = 0, n = count (5.0f, 16.0f); i < n; ++i)
            {
                p.kind = flake;
                p.x = cx + rand (-0.4f, 0.4f) * kw;
                p.y = top - rand (0.0f, 4.0f) * s;
                p.vx = rand (-100.0f, 100.0f) * sp;
                p.vy = -rand (130.0f, 400.0f) * (0.5f + v) * sp;
                p.life = rand (2.0f, 3.4f);
                p.size = rand (4.0f, 8.0f) * (0.7f + 0.6f * v) * s;
                p.brightness = 0.6f + 0.4f * v;
                p.heat = 0.3f;
                p.gravityScale = 0.3f;
                p.windScale = 1.0f;
                p.angle = rand (0.0f, 6.2832f);
                p.spin = rand (-1.5f, 1.5f);
                if (! spawn()) return;
            }

            for (int i = 0, n = count (3.0f, 8.0f); i < n; ++i)   // a few quick sparkles
            {
                p.kind = streak;
                p.x = cx + rand (-0.3f, 0.3f) * kw;
                p.y = top - rand (0.0f, 2.0f) * s;
                p.vx = rand (-160.0f, 160.0f) * sp;
                p.vy = -rand (250.0f, 520.0f) * (0.5f + v) * sp;
                p.life = rand (0.4f, 0.8f);
                p.size = rand (1.0f, 1.8f) * s;
                p.brightness = 0.7f;
                p.heat = 1.0f;
                p.gravityScale = 0.6f;
                p.windScale = 0.0f;
                p.spin = 0.0f;
                if (! spawn()) return;
            }
            p.spin = 0.0f;
            break;

        case arcs:
            for (int i = 0, n = count (6.0f, 26.0f); i < n; ++i)
            {
                const float a = rand (-1.35f, 1.35f);
                const float speed = rand (300.0f, 950.0f) * (0.4f + v) * sp;
                p.kind = streak;
                p.x = cx + rand (-0.3f, 0.3f) * kw;
                p.y = top - rand (0.0f, 2.0f) * s;
                p.vx = std::sin (a) * speed;
                p.vy = -std::cos (a) * speed;
                p.life = rand (0.25f, 0.6f);
                p.size = rand (1.0f, 2.0f) * (0.8f + 0.4f * v) * s;
                p.brightness = 0.8f + 0.2f * v;
                p.heat = 1.0f;
                p.gravityScale = 1.6f;
                p.windScale = 0.0f;
                if (! spawn()) return;
            }
            break;

        default:
            break;
    }
}

void ElementSparkLayer::shed (int note, float velocity, bool faint, const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto key = layout.getKeyBounds (note);
    const float s = frame.scale;
    const float top = layout.getBounds().getY();
    const float kw = key.getWidth();
    const float cx = key.getCentreX();
    const auto c = faint ? frame.settings.theme.sustained : colourFor (note, frame);
    const float v = velocity;
    const float sp = s * speedScale;
    const float dim = faint ? 0.7f : 1.0f;

    ElementParticle p;
    p.r = c.r;  p.g = c.g;  p.b = c.b;
    p.phase = rand (0.0f, 6.2832f);

    switch (style)
    {
        case embers:
            p.kind = streak;
            p.x = cx + rand (-0.35f, 0.35f) * kw;
            p.y = top - rand (0.0f, 4.0f) * s;
            p.vx = rand (-20.0f, 20.0f) * sp;
            p.vy = -rand (60.0f, 150.0f) * sp;
            p.life = rand (1.0f, 2.2f);
            p.size = rand (1.2f, 2.2f) * s;
            p.brightness = (0.4f + 0.35f * v) * dim;
            p.heat = rand (0.2f, 0.6f);
            p.gravityScale = -0.3f;
            break;

        case bubbles:
            p.kind = bubble;
            p.x = cx + rand (-0.4f, 0.4f) * kw;
            p.y = top - rand (0.0f, 6.0f) * s;
            p.vx = rand (-10.0f, 10.0f) * sp;
            p.vy = -rand (30.0f, 90.0f) * sp;
            p.life = rand (2.0f, 3.5f);
            p.size = rand (1.8f, 4.0f) * s;
            p.brightness = (0.35f + 0.3f * v) * dim;
            p.gravityScale = -0.25f;
            break;

        case dust:   // grit crumbling off the stone, falling back down
            p.kind = shard;
            p.x = cx + rand (-0.5f, 0.5f) * kw;
            p.y = top - rand (30.0f, 220.0f) * s;
            p.vx = rand (-15.0f, 15.0f) * sp;
            p.vy = rand (0.0f, 30.0f) * sp;
            p.life = rand (0.9f, 1.6f);
            p.size = rand (1.4f, 2.8f) * s;
            p.brightness = 0.9f * dim;
            p.gravityScale = 1.0f;
            p.windScale = 0.3f;
            p.angle = rand (0.0f, 6.2832f);
            p.spin = rand (-6.0f, 6.0f);
            break;

        case gust:
            p.kind = streak;
            p.x = cx + rand (-0.35f, 0.35f) * kw;
            p.y = top - rand (10.0f, 120.0f) * s;
            p.vx = rand (-10.0f, 10.0f) * sp;
            p.vy = -rand (40.0f, 120.0f) * sp;
            p.life = rand (1.2f, 2.2f);
            p.size = rand (1.0f, 1.8f) * s;
            p.brightness = (0.3f + 0.3f * v) * dim;
            p.heat = 0.2f;
            p.gravityScale = -0.05f;
            p.windScale = rand (0.7f, 1.2f);
            break;

        case glints:   // falling glints over the held key
            p.kind = flake;
            p.x = cx + rand (-2.5f, 2.5f) * kw;
            p.y = top * rand (0.05f, 0.6f);
            p.vx = rand (-10.0f, 10.0f) * sp;
            p.vy = rand (10.0f, 40.0f) * sp;
            p.life = rand (2.0f, 3.2f);
            p.size = rand (2.5f, 5.0f) * s;
            p.brightness = (0.35f + 0.3f * v) * dim;
            p.heat = 0.2f;
            p.gravityScale = 0.12f;
            p.angle = rand (0.0f, 6.2832f);
            p.spin = rand (-1.0f, 1.0f);
            break;

        case arcs:   // crackle: tiny short sparks jumping off the key top
        {
            const float a = rand (-1.5f, 1.5f);
            const float speed = rand (150.0f, 420.0f) * sp;
            p.kind = streak;
            p.x = cx + rand (-0.4f, 0.4f) * kw;
            p.y = top - rand (0.0f, 3.0f) * s;
            p.vx = std::sin (a) * speed;
            p.vy = -std::cos (a) * speed;
            p.life = rand (0.1f, 0.25f);
            p.size = rand (0.9f, 1.6f) * s;
            p.brightness = (0.6f + 0.3f * v) * dim;
            p.heat = 1.0f;
            p.gravityScale = 1.0f;
            p.windScale = 0.0f;
            break;
        }

        default:
            return;
    }

    p.life *= lifeScale;
    p.size *= sizeScale;
    particles.spawn (p);
}

//==============================================================================
void ElementSparkLayer::buildQuads (const FrameContext& frame)
{
    const auto& hot = frame.settings.theme.hot;
    const float streakSeconds = style == gust ? 0.14f : (style == arcs ? 0.035f : 0.06f);

    for (const auto& p : particles)
    {
        const float t = p.age / p.life;
        const float fadeIn = juce::jmin (1.0f, p.age / 0.04f);
        const float fadeOut = std::pow (1.0f - t, 1.2f);
        float alpha = p.brightness * fadeIn * fadeOut;

        // Per-style life: embers flicker, flakes twinkle.
        if (style == embers)
            alpha *= 0.6f + 0.4f * std::sin (p.age * 17.0f + p.phase) * std::sin (p.age * 6.3f + p.phase * 2.0f);
        else if (style == glints && p.kind == flake)
            alpha *= 0.4f + 0.6f * std::pow (std::abs (std::sin (p.age * 3.2f + p.phase)), 4.0f);

        if (alpha <= 0.002f)
            continue;

        // White-hot at birth, cooling to the particle's own colour.
        const float cool = juce::jlimit (0.0f, 1.0f, t * 1.8f + (1.0f - p.heat) * 0.6f);
        const Rgba colour { hot.r + (p.r - hot.r) * cool, hot.g + (p.g - hot.g) * cool, hot.b + (p.b - hot.b) * cool, alpha };
        const ElementQuadBatch::Params params { (float) p.kind, p.phase, 0.0f, 0.0f };

        if (p.kind == streak)
        {
            const float speed = std::sqrt (p.vx * p.vx + p.vy * p.vy);
            float dx = 0.0f, dy = -1.0f;

            if (speed > 1.0e-3f)
            {
                dx = p.vx / speed;
                dy = p.vy / speed;
            }

            const float halfLength = p.size + speed * streakSeconds * 0.5f;
            const float cx = p.x - dx * (halfLength - p.size);
            const float cy = p.y - dy * (halfLength - p.size);
            batch.addOriented (cx, cy, dx, dy, halfLength, p.size, colour, params);
            continue;
        }

        float x = p.x;

        if (p.kind == bubble)   // wobble side to side as it rises
            x += std::sin (p.age * 4.5f + p.phase) * p.size * 0.9f;

        const float growth = p.kind == puff ? 1.0f + t * 1.2f : 1.0f;
        const float half = p.size * growth;
        batch.addOriented (x, p.y, std::sin (p.angle), -std::cos (p.angle), half, half, colour, params);
    }
}
} // namespace glitter::render
