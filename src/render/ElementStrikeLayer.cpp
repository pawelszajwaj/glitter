#include "ElementStrikeLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"

#include <cmath>

namespace glitter::render
{
using namespace juce::gl;

namespace
{
// Quad kinds (params.x). params.y: progress 0–1 (frost: height in key widths),
// params.z: seed, params.w: frost reach in key widths.
constexpr float kindFlare = 0.0f, kindRipple = 1.0f, kindQuake = 2.0f, kindSwirl = 3.0f, kindFrost = 4.0f,
                kindBolt = 5.0f, kindFlash = 6.0f, kindGlow = 7.0f;

const char* const fragmentBody = R"(
uniform float time;
uniform vec3 hot;
uniform vec3 accent;

vec4 flarePlume (vec2 uv, float p, float seed)
{
    float y = 1.0 - uv.y;   // 0 at the key, 1 at the top of the plume
    float n = fbm (vec2 (uv.x * 2.0 + seed * 10.0, y * 3.0 - time * 3.5));
    float width = (1.0 - y) * (0.45 + 0.55 * n) * (1.0 - 0.4 * p);
    float d = abs (uv.x) / max (width, 0.01);
    float reach = 1.0 - smoothstep (0.35 + 0.65 * sqrt (p), 1.0, y);
    float body = (1.0 - smoothstep (0.35, 1.0, d)) * reach * step (0.001, width);
    float env = pow (1.0 - p, 1.5) * smoothstep (0.0, 0.06, p);
    vec3 col = mix (vColour.rgb, hot, clamp ((1.0 - d) * (1.0 - y), 0.0, 1.0) * 0.9);
    return vec4 (col, body * env);
}

vec4 rippleRings (vec2 uv, float p)
{
    float d = length (uv);
    float w = 0.0;

    for (int i = 0; i < 3; ++i)
    {
        float fi = float (i);
        float r = p * (1.0 - 0.2 * fi);
        w += exp (-pow ((d - r) * (20.0 + 12.0 * fi), 2.0)) * (1.0 - 0.3 * fi) * step (0.0, r);
    }

    float env = pow (1.0 - p, 1.6) * smoothstep (0.0, 0.05, p);
    return vec4 (mix (vColour.rgb, hot, w * 0.35), w * env);
}

vec4 quakeShock (vec2 uv, float p, float seed)
{
    float front = sqrt (p);
    float ax = abs (uv.x);
    float y = 1.0 - uv.y;   // 0 at the keys
    float h = (0.35 + 0.65 * noise (vec2 (uv.x * 9.0 + seed * 20.0, time * 1.5))) * (1.0 - 0.6 * ax);
    float wall = exp (-pow ((ax - front) * 8.0, 2.0)) * (1.0 - smoothstep (h * 0.5, h, y));
    float dust = (1.0 - smoothstep (h * 0.3, h * 0.8, y)) * smoothstep (front + 0.05, front - 0.5, ax) * 0.3
               * noise (vec2 (uv.x * 14.0 - time, y * 6.0 + seed * 5.0));
    float crackY = 0.05 + 0.04 * noise (vec2 (uv.x * 30.0 + seed * 7.0, 0.0));
    float crack = exp (-pow ((y - crackY) * 45.0, 2.0)) * step (ax, front);
    float env = pow (1.0 - p, 1.2);
    vec3 col = mix (vColour.rgb, hot, crack * 0.7);
    return vec4 (col, (wall * 0.8 + dust + crack * 1.2) * env);
}

vec4 swirlEddy (vec2 uv, float p, float seed)
{
    float r = length (uv);
    float a = atan (uv.y, uv.x);
    float dir = seed > 0.5 ? 1.0 : -1.0;
    float spiral = sin (a * 2.0 * dir + log (max (r, 0.02)) * 5.0 - p * 16.0);
    float arm = smoothstep (0.55, 1.0, spiral) * (1.0 - smoothstep (0.7, 1.0, r)) * smoothstep (0.08, 0.3, r);
    float env = pow (1.0 - p, 1.3) * smoothstep (0.0, 0.08, p);
    return vec4 (mix (vColour.rgb, hot, arm * 0.3), arm * env);
}

vec4 frostCreep (vec2 q, float height, float reach, float seed)
{
    float ax = abs (q.x);
    float atEdge = 1.0 - smoothstep (reach * 0.7, reach, ax);
    float h = height * (0.35 + 0.65 * noise (vec2 (q.x * 1.3 + seed * 9.0, 0.5))) * (1.0 - 0.6 * ax / max (reach, 0.01));
    float under = 1.0 - smoothstep (h * 0.6, h, q.y);

    vec2 g = q * 2.6 + seed * 13.0;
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

    float edge = 1.0 - smoothstep (0.0, 0.09, sqrt (d2) - sqrt (d1));
    float fill = 0.12 + 0.12 * hash12 (nearest);
    float tw = pow (max (0.0, sin (time * 2.5 + hash12 (nearest) * 60.0)), 30.0)
             * (1.0 - smoothstep (0.0, 0.015, d1));
    float a = (edge * 0.85 + fill) * atEdge * under + tw * under * 1.5;
    return vec4 (mix (vColour.rgb, hot, edge * 0.5 + tw), a);
}

vec4 boltSegment (vec2 uv, float width)
{
    float x = uv.x * 6.0;   // the quad is six core widths either side
    float core = exp (-x * x * 1.5);
    float halo = exp (-abs (x) * 1.1) * 0.4;
    vec3 col = mix (vColour.rgb, hot, core);
    return vec4 (col, core + halo);
}

void main()
{
    float kind = vParams.x;
    vec4 c;

    if (kind < 0.5)        c = flarePlume (vUv, vParams.y, vParams.z);
    else if (kind < 1.5)   c = rippleRings (vUv, vParams.y);
    else if (kind < 2.5)   c = quakeShock (vUv, vParams.y, vParams.z);
    else if (kind < 3.5)   c = swirlEddy (vUv, vParams.y, vParams.z);
    else if (kind < 4.5)   c = frostCreep (vUv, vParams.y, vParams.w, vParams.z);
    else if (kind < 5.5)   c = boltSegment (vUv, vParams.w);
    else if (kind < 6.5)   c = vec4 (vColour.rgb, 1.0);
    else                   c = vec4 (mix (vColour.rgb, hot, 0.6), exp (-dot (vUv, vUv) * 4.0));

    gl_FragColor = vec4 (c.rgb, clamp (c.a, 0.0, 4.0) * vColour.a);
}
)";

const LayerRegistration registration { LayerType::of<ElementStrikeLayer> ("elementStrike", "Strike effects") };

// Bolt timing: first stroke, a dark gap, the re-strike, then the afterglow.
constexpr float boltFirst = 0.06f, boltGap = 0.10f, boltSecond = 0.17f;

float boltEnvelope (float age, float afterglow) noexcept
{
    if (age < boltFirst)   return 1.0f;
    if (age < boltGap)     return 0.25f;
    if (age < boltSecond)  return 0.9f;
    return 0.4f * afterglow * std::exp (-(age - boltSecond) * 3.0f);
}
} // namespace

ElementStrikeLayer::ElementStrikeLayer() = default;

ParamSpecs ElementStrikeLayer::getParamSpecs()
{
    return { ParamSpec::choice ("style", "Style", { "flare", "ripple", "quake", "swirl", "frost", "bolt" }, ripple),
             ParamSpec::number ("size", "Size", 1.0f, 0.2f, 3.0f),
             ParamSpec::number ("duration", "Duration", 1.0f, 0.2f, 3.0f),
             ParamSpec::number ("brightness", "Brightness", 1.0f, 0.0f, 3.0f),
             ParamSpec::colour ("tint", "Tint", { 1.0f, 1.0f, 1.0f, 1.0f }),
             ParamSpec::number ("tintAmount", "Tint amount", 0.0f, 0.0f, 1.0f),
             ParamSpec::colour ("accent", "Afterglow / flash colour", { 0.6f, 0.45f, 1.0f, 1.0f }),
             ParamSpec::toggle ("flash", "Flash on hard hits", true),
             ParamSpec::number ("flashThreshold", "Flash from velocity", 0.7f, 0.0f, 1.0f),
             ParamSpec::number ("afterglow", "Afterglow", 1.0f, 0.0f, 2.0f),
             ParamSpec::number ("minVelocity", "Minimum velocity", 0.0f, 0.0f, 1.0f),
             ParamSpec::number ("wind", "Wind (swirl drift)", 1.0f, -3.0f, 3.0f) };
}

void ElementStrikeLayer::applyParams (const LayerParams& p)
{
    style = p.getChoice ("style", ripple);
    sizeScale = p.getNumber ("size", 1.0f);
    durationScale = p.getNumber ("duration", 1.0f);
    brightness = p.getNumber ("brightness", 1.0f);
    tint = p.getColour ("tint");
    tintAmount = p.getNumber ("tintAmount", 0.0f);
    accent = p.getColour ("accent");
    flashOn = p.getToggle ("flash", true);
    flashThreshold = p.getNumber ("flashThreshold", 0.7f);
    afterglow = p.getNumber ("afterglow", 1.0f);
    minVelocity = p.getNumber ("minVelocity", 0.0f);
    wind = p.getNumber ("wind", 1.0f);
}

void ElementStrikeLayer::contextCreated (juce::OpenGLContext& context)
{
    if (! batch.create (context, fragmentBody, "ElementStrikeLayer"))
        return;

    auto* program = batch.getProgram();
    uTime = makeUniform (program, "time");
    uHot = makeUniform (program, "hot");
    uAccent = makeUniform (program, "accent");
}

void ElementStrikeLayer::contextClosing()
{
    for (auto* u : { &uTime, &uHot, &uAccent })
        *u = nullptr;

    batch.release();
}

float ElementStrikeLayer::getLife (float v) const noexcept
{
    float life = 1.0f;

    switch (style)
    {
        case flare:  life = 0.55f + 0.35f * v; break;
        case ripple: life = 1.3f + 1.3f * v;   break;
        case quake:  life = 0.9f + 0.8f * v;   break;
        case swirl:  life = 1.4f + 1.0f * v;   break;
        case frost:  life = 1.6f + 1.2f * v;   break;   // melting, after the note ends
        case bolt:   return boltSecond + 0.05f + 1.6f * afterglow * durationScale;
        default: break;
    }

    return life * durationScale;
}

void ElementStrikeLayer::render (const FrameContext& frame)
{
    clock += frame.deltaTime;
    listen (frame);
    advance (frame);
    addQuads (frame);

    if (batch.isEmpty() || ! batch.use (frame.view.getWidth(), frame.view.getHeight()))
    {
        batch.clear();
        return;
    }

    glBlendFunc (GL_SRC_ALPHA, GL_ONE);   // light

    const auto& hot = frame.settings.theme.hot;
    uTime->set ((GLfloat) std::fmod (clock, 1000.0));
    uHot->set (hot.r, hot.g, hot.b);
    uAccent->set (accent.r, accent.g, accent.b);
    batch.draw();
}

//==============================================================================
void ElementStrikeLayer::listen (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const bool visible = ! layout.getBounds().isEmpty();

    for (int n = layout.getLowestNote(); n <= layout.getHighestNote(); ++n)
    {
        const auto& key = frame.keyboard.getKey (n);
        const auto idx = static_cast<size_t> (n);

        if (key.pressCount == seenPressCount[idx])
            continue;

        seenPressCount[idx] = key.pressCount;

        if (visible && frame.time - key.pressTime < 0.25 && key.velocity >= minVelocity && brightness > 0.0f)
            start (n, key, frame);
    }
}

void ElementStrikeLayer::start (int note, const KeyboardState::Key& key, const FrameContext& frame)
{
    if (style == bolt)
    {
        // A chord makes at most two bolts at once (more just whites out the screen).
        int fresh = 0;

        for (int i = 0; i < numStrikes; ++i)
            fresh += strikes[static_cast<size_t> (i)].age < 0.08f ? 1 : 0;

        if (fresh >= 2)
            return;
    }

    // Pool full: replace the strike furthest through its life.
    int slot = numStrikes;

    if (numStrikes >= maxStrikes)
    {
        slot = 0;
        float most = -1.0f;

        for (int i = 0; i < numStrikes; ++i)
        {
            const auto& s = strikes[static_cast<size_t> (i)];
            const float progress = s.sounding ? 0.0f : s.age / s.life;

            if (progress > most)
            {
                most = progress;
                slot = i;
            }
        }
    }
    else
    {
        ++numStrikes;
    }

    auto& s = strikes[static_cast<size_t> (slot)];
    s.note = note;
    s.pressCount = key.pressCount;
    s.x = frame.layout.getKeyCentreX (note);
    s.velocity = key.velocity;
    s.seed = (float) std::fmod (note * 0.618034 + key.pressCount * 0.414214, 1.0);
    s.age = 0.0f;
    s.life = getLife (key.velocity);
    s.heldFor = 0.0f;
    s.sounding = style == frost;
    s.restruck = false;
    s.colour = frame.noteColours[static_cast<size_t> (note)].interpolatedWith (tint, tintAmount);

    if (style == bolt)
    {
        const auto keyTop = frame.layout.getBounds().getY();
        const auto width = frame.view.getWidth();
        const auto startX = s.x + (s.seed - 0.5f) * 0.3f * width;
        s.path.generate (startX, -10.0f * frame.scale, s.x, keyTop, ++boltCounter, 0.55f, 1 + juce::roundToInt (2.0f * key.velocity));

        if (flashOn && key.velocity >= flashThreshold && flashLevel < 0.3f)   // not while still flashing
            flashLevel = 0.55f + 0.45f * key.velocity;
    }
}

void ElementStrikeLayer::advance (const FrameContext& frame)
{
    const auto dt = (float) frame.deltaTime;
    using PedalDisplay = RenderSettings::PedalDisplay;
    const bool pedalOff = frame.settings.pedal == PedalDisplay::off;

    flashLevel *= std::exp (-9.0f * dt);

    for (int i = numStrikes; --i >= 0;)
    {
        auto& s = strikes[static_cast<size_t> (i)];

        if (s.sounding)
        {
            const auto& key = frame.keyboard.getKey (s.note);
            s.sounding = key.pressCount == s.pressCount && (pedalOff ? key.down : key.isSounding());

            if (s.sounding)
            {
                s.heldFor += dt;
                continue;
            }
        }

        s.age += dt;

        if (style == bolt && ! s.restruck && s.age >= boltGap)
        {
            // The re-strike takes a slightly different path down the same channel.
            s.restruck = true;
            const auto& first = s.path[0];
            const auto& last = s.path[BoltPath::mainSegments - 1];
            s.path.generate (first.x0, first.y0, last.x1, last.y1, ++boltCounter, 0.45f,
                             juce::roundToInt (2.0f * s.velocity));
        }

        if (s.age >= s.life)
            s = strikes[static_cast<size_t> (--numStrikes)];   // swap-remove
    }
}

//==============================================================================
void ElementStrikeLayer::addQuads (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto keyTop = layout.getBounds().getY();
    const float sc = frame.scale * sizeScale;
    const float kw = layout.getWhiteKeyWidth();

    if (layout.getBounds().isEmpty())
        return;

    if (style == bolt && flashLevel > 0.01f)
        batch.addRect (frame.view, 0.0f, 0.0f, 1.0f, 1.0f, accent.withAlpha (flashLevel * 0.13f * juce::jmin (1.0f, brightness)),
                       { kindFlash, 0.0f, 0.0f, 0.0f });

    for (int i = 0; i < numStrikes; ++i)
    {
        const auto& s = strikes[static_cast<size_t> (i)];
        const float v = s.velocity;
        const float p = juce::jlimit (0.0f, 1.0f, s.age / s.life);
        const float a = (0.55f + 0.45f * v) * brightness;

        switch (style)
        {
            case flare:
            {
                const float w = kw * (1.6f + 1.6f * v) * sizeScale;
                const float h = (110.0f + 300.0f * v) * sc;
                batch.addRect ({ s.x - w, keyTop - h, 2.0f * w, h }, -1.0f, 0.0f, 1.0f, 1.0f, s.colour.withAlpha (a),
                               { kindFlare, p, s.seed, v });
                break;
            }

            case ripple:
            {
                const float r = (70.0f + 300.0f * v) * sc;
                const float h = r * 0.42f;
                batch.addRect ({ s.x - r, keyTop - h, 2.0f * r, 2.0f * h }, -1.0f, -1.0f, 1.0f, 1.0f,
                               s.colour.withAlpha (a), { kindRipple, p, s.seed, v });
                break;
            }

            case quake:
            {
                const float r = kw * (3.0f + 22.0f * v) * sizeScale;
                const float h = (30.0f + 70.0f * v) * sc;
                batch.addRect ({ s.x - r, keyTop - h, 2.0f * r, h + 2.0f * frame.scale }, -1.0f, 0.0f, 1.0f, 1.0f,
                               s.colour.withAlpha (a), { kindQuake, p, s.seed, v });
                break;
            }

            case swirl:
            {
                const float r = (40.0f + 130.0f * v) * sc * (0.6f + 0.7f * p);
                const float drift = wind * 140.0f * frame.scale * s.age;
                const float cy = keyTop - r * 0.7f - 60.0f * frame.scale * s.age;
                batch.addRect ({ s.x + drift - r, cy - r, 2.0f * r, 2.0f * r }, -1.0f, -1.0f, 1.0f, 1.0f,
                               s.colour.withAlpha (a), { kindSwirl, p, s.seed, v });
                break;
            }

            case frost:
            {
                // Grows along the keyboard while the note sounds, then melts.
                const float grow = juce::jmin (1.0f, std::sqrt (s.heldFor / 1.5f));
                const float reach = (1.2f + (3.0f + 11.0f * v) * grow) * sizeScale;   // key widths
                const float height = (0.8f + 1.8f * v) * sizeScale * (0.4f + 0.6f * grow);
                const float melt = s.sounding ? 1.0f : std::pow (1.0f - p, 1.4f);
                batch.addRect ({ s.x - reach * kw, keyTop - height * kw, 2.0f * reach * kw, height * kw },
                               -reach, height, reach, 0.0f, s.colour.withAlpha (a * 0.3f * melt),
                               { kindFrost, height, s.seed, reach });
                break;
            }

            case bolt:
                addBolt (s, frame, keyTop);
                break;

            default:
                break;
        }
    }
}

void ElementStrikeLayer::addBolt (const Strike& s, const FrameContext& frame, float keyTop)
{
    const float env = boltEnvelope (s.age, afterglow);

    if (env <= 0.003f)
        return;

    const float v = s.velocity;
    const float glowing = s.age >= boltSecond ? 1.0f : 0.0f;   // afterglow: accent colour, thinner
    const auto colour = s.colour.interpolatedWith (accent, glowing).withAlpha (env * (0.6f + 0.4f * v) * brightness);
    const float coreWidth = (1.3f + 2.0f * v) * frame.scale * sizeScale * (glowing > 0.0f ? 0.8f : 1.0f);

    for (const auto& seg : s.path)
    {
        const float dx = seg.x1 - seg.x0, dy = seg.y1 - seg.y0;
        const float len = std::sqrt (dx * dx + dy * dy);

        if (len < 1.0e-3f)
            continue;

        const float w = coreWidth * seg.width;
        const float halfWidth = w * 6.0f;
        batch.addOriented ((seg.x0 + seg.x1) * 0.5f, (seg.y0 + seg.y1) * 0.5f, dx / len, dy / len,
                           len * 0.5f + w * 0.5f, halfWidth, colour.withMultipliedAlpha (0.5f + 0.5f * seg.width),
                           { kindBolt, 0.0f, s.seed, seg.width });
    }

    // Where it hits the key.
    const float r = (26.0f + 60.0f * v) * frame.scale * sizeScale;
    batch.addRect ({ s.x - r, keyTop - r, 2.0f * r, 2.0f * r }, -1.0f, -1.0f, 1.0f, 1.0f, colour,
                   { kindGlow, 0.0f, s.seed, 0.0f });
}
} // namespace glitter::render
