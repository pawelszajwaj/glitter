#include "ElementTrailLayer.h"

#include "KeyboardLayout.h"
#include "LayerRegistry.h"

#include <cmath>

namespace glitter::render
{
using namespace juce::gl;

namespace
{
constexpr float minWidthRatio = 0.5f;     // of the key width, at velocity 0
constexpr float minBrightness = 0.45f;    // at velocity 0
constexpr float minLengthLogical = 2.0f;
constexpr float stemWidthRatio = 0.45f;   // PedalDisplay::lines

// uv.x: across, in half-widths of the bar (|x| = 1 is the bar's edge).
// uv.y: k, down from the strike moment (the head), in half-widths; the bar ends at L.
// params: seed, L, velocity, kind (0 = shape, 1 = plain pedal stem).
const char* const fragmentBody = R"(
uniform float time;
uniform float shape;
uniform vec3 hot;
uniform vec3 edgeColour;
uniform float motion;
uniform float glow;
uniform float lean;
uniform float fadeStart;

vec4 flame (float x, float k, float L, float seed, float vel, vec3 note)
{
    float t = time;
    float n1 = fbm (vec2 (x * 0.7 + seed * 17.0, k * 0.22 + t * 2.6));
    float n2 = noise (vec2 (k * 0.35 + t * 3.4, seed * 31.0));
    float sway = (n2 - 0.5) * 0.9 * motion;
    float w = 1.0 + (n1 - 0.5) * 1.2 * motion;
    float taper = 1.0;

    if (k < 0.0)
    {
        float tongue = 2.5 + 4.0 * vel;
        taper = clamp (1.0 + k / tongue, 0.0, 1.0);
        w *= pow (taper, 0.8) * (0.55 + 0.8 * noise (vec2 (x * 1.8 + seed * 5.0, k * 0.6 + t * 5.0)));
    }

    float d = abs (x - sway) / max (w, 0.05);
    d += (fbm (vec2 (x * 2.0 - seed, k * 0.5 + t * 4.0)) - 0.5) * 0.35 * motion;
    float body = 1.0 - smoothstep (0.55, 1.0, d);
    float core = 1.0 - smoothstep (0.0, 0.55, d);
    vec3 col = mix (edgeColour, note, smoothstep (1.0, 0.45, d));
    col = mix (col, hot, core * (0.3 + 0.6 * vel));
    float a = body * (0.55 + 0.45 * core) * taper;
    a += glow * 0.22 * exp (-max (d - 1.0, 0.0) * 1.6) * (1.0 - body) * max (taper, 0.3);
    return vec4 (col, a);
}

vec4 wave (float x, float k, float L, float seed, float vel, vec3 note)
{
    float t = time;
    float ph = seed * 6.283;
    float off = motion * (0.55 * sin (k * 0.32 - t * 2.6 + ph) + 0.2 * sin (k * 0.9 - t * 4.1 + ph * 2.0));
    float w = 0.8 + 0.2 * sin (k * 0.6 + t * 1.7 + ph);
    float xo = x - off;
    float d = k < 0.0 ? length (vec2 (xo / w, k)) : abs (xo) / w;
    float body = 1.0 - smoothstep (0.75, 1.0, d);
    float rim = exp (-pow ((d - 0.82) * 7.0, 2.0));
    float bands = 0.5 + 0.5 * sin (k * 1.1 - t * 3.0 + xo * 1.5 + noise (vec2 (k * 0.3, t)) * 3.0);
    vec3 col = mix (note, hot, rim * 0.6 + bands * 0.2 * body);
    float a = body * (0.26 + 0.2 * bands) + rim * 0.75;
    a += glow * 0.2 * exp (-max (d - 1.0, 0.0) * 1.8);
    return vec4 (col, a);
}

vec4 rock (float x, float k, float L, float seed, float vel, vec3 note)
{
    float cellLen = 3.4;
    float id0 = floor (k / cellLen);
    float slope = (hash11 (id0 * 7.3 + seed * 13.0) - 0.5) * 0.5;
    float kk = (k + slope * x) / cellLen;
    float id = floor (kk);
    float f = fract (kk);
    float wS = 0.8 + 0.35 * hash11 (id * 3.1 + seed * 5.0);
    float ox = (hash11 (id * 5.7 + seed * 9.0) - 0.5) * 0.45 * motion;
    float w = wS * (1.0 - 0.4 * pow (abs (2.0 * f - 1.0), 3.0));
    float xo = x - ox;
    float d = abs (xo) / w;
    float gap = 0.04 + 0.03 * motion;
    float solid = smoothstep (gap, gap + 0.04, f) * (1.0 - smoothstep (0.97, 1.0, f));
    float inside = (1.0 - smoothstep (0.9, 1.0, d)) * solid * step (0.0, k);

    float ridge = (hash11 (id * 2.3 + seed) - 0.5) * 0.5 * w + (f - 0.5) * 0.35 * w;
    float shade = xo < ridge ? 1.0 : 0.6;
    shade += f < 0.28 ? 0.18 : 0.0;
    shade *= 1.0 - 0.35 * smoothstep (0.7, 1.0, d);
    float grain = 0.8 + 0.35 * noise (vec2 (x * 5.0, k * 5.0) + seed * 40.0);
    vec3 stone = mix (edgeColour, note, 0.4 + 0.2 * vel) * shade * grain;

    // Light glows through the cracks between the shards and around them.
    float near = (1.0 - smoothstep (0.9, 1.6, d)) * step (0.0, k) * step (k, L);
    float seam = near * (1.0 - solid);
    float halo = glow * 0.16 * exp (-max (d - 1.0, 0.0) * 2.0) * step (-0.5, k);
    vec3 col = mix (mix (note, hot, 0.5), stone, inside);
    float a = max (inside, max (seam * 0.85, halo));
    return vec4 (col, a);
}

vec4 wisp (float x, float k, float L, float seed, float vel, vec3 note)
{
    float t = time;
    float rise = max (L - k, 0.0);
    float amp = motion * min (rise * 0.06, 2.4);
    float drift = lean * min (rise * 0.05, 3.0);
    float sum = 0.0;

    for (int i = 0; i < 3; ++i)
    {
        float fi = float (i);
        float off = drift + amp * sin (k * (0.16 + 0.05 * fi) - t * (1.1 + 0.35 * fi) + seed * 6.28 + fi * 2.1);
        float thick = 0.32 + 0.1 * fi;
        float dx = (x - off) / thick;
        sum += exp (-dx * dx) * (1.0 - 0.25 * fi);
    }

    float tail = smoothstep (-2.0, 4.0, k);   // the oldest end thins out
    vec3 col = mix (note, hot, clamp (sum - 0.7, 0.0, 1.0) * 0.6);
    float a = sum * 0.5 * tail;
    a += glow * 0.08 * sum * tail;
    return vec4 (col, a);
}

vec4 crystal (float x, float k, float L, float seed, float vel, vec3 note)
{
    float t = time;
    float cellLen = 3.2;
    float kk = k / cellLen;
    float id = floor (kk);
    float f = fract (kk);
    float w = (0.75 + 0.3 * hash11 (id * 4.3 + seed * 7.0)) * clamp ((1.0 - abs (2.0 * f - 1.0)) * 2.4, 0.0, 1.0);
    float xn = x / max (w, 0.001);
    float inside = (1.0 - smoothstep (0.94, 1.0, abs (xn))) * step (0.02, w) * step (0.0, k);

    float facet = xn < -0.34 ? 0.55 : (xn > 0.34 ? 0.3 : 0.85);
    facet += f < 0.5 ? 0.12 : 0.0;
    facet += 0.12 * motion * sin (t * 1.5 + id * 2.0 + seed * 7.0);
    float lines = max (smoothstep (0.8, 0.97, abs (xn)), 1.0 - smoothstep (0.0, 0.06, abs (abs (xn) - 0.34)));

    float tw = pow (max (0.0, sin (t * 2.0 + hash11 (id + seed * 11.0) * 50.0)), 40.0);
    float sx = x, sy = (f - 0.5) * cellLen;
    float star = tw * (exp (-(sx * sx + sy * sy) * 6.0) + exp (-abs (sx) * 14.0 - abs (sy) * 2.0)
                       + exp (-abs (sy) * 14.0 - abs (sx) * 2.0)) * step (0.0, k);

    float halo = glow * 0.12 * exp (-max (abs (x) - 1.0, 0.0) * 2.0) * step (0.0, k);
    vec3 col = mix (mix (edgeColour, note, facet), hot, clamp (lines * 0.8 + star, 0.0, 1.0));
    float a = inside * (0.2 + 0.35 * facet + lines * 0.7) + star + halo;
    return vec4 (col, a);
}

vec4 bolt (float x, float k, float L, float seed, float vel, vec3 note)
{
    float t = time;
    float segLen = 2.2;
    float j = floor (k / segLen);
    float f = fract (k / segLen);
    float flick = floor (t * 12.0);
    float a0 = hash11 (j * 1.7 + seed * 13.0 + flick * 7.13) - 0.5;
    float a1 = hash11 ((j + 1.0) * 1.7 + seed * 13.0 + flick * 7.13) - 0.5;
    float off = mix (a0, a1, f) * 2.2 * motion;
    float dx = x - off;
    float core = exp (-dx * dx * 18.0);
    float halo = exp (-abs (dx) * 1.4) * 0.35 * glow;
    float pulse = pow (0.5 + 0.5 * sin (k * 0.35 - t * 22.0 + seed * 20.0), 10.0);
    vec3 col = mix (note, hot, core * 0.85);
    float a = (core * (0.85 + 0.5 * pulse) + halo * (0.6 + 0.4 * pulse)) * exp (min (k, 0.0) * 1.5);
    return vec4 (col, a);
}

vec4 stem (float x)
{
    float a = exp (-x * x * 4.0) * 0.8 + 0.15 * exp (-abs (x)) * glow;
    return vec4 (mix (vColour.rgb, hot, exp (-x * x * 16.0) * 0.3), a);
}

void main()
{
    float x = vUv.x;
    float k = vUv.y;
    float seed = vParams.x;
    float L = vParams.y;
    float vel = vParams.z;
    vec3 note = vColour.rgb;
    vec4 c;

    if (vParams.w > 0.5)      c = stem (x);
    else if (shape < 0.5)     c = flame (x, k, L, seed, vel, note);
    else if (shape < 1.5)     c = wave (x, k, L, seed, vel, note);
    else if (shape < 2.5)     c = rock (x, k, L, seed, vel, note);
    else if (shape < 3.5)     c = wisp (x, k, L, seed, vel, note);
    else if (shape < 4.5)     c = crystal (x, k, L, seed, vel, note);
    else                      c = bolt (x, k, L, seed, vel, note);

    // Soft end where a released bar's bottom is.
    c.a *= 1.0 - smoothstep (L - 0.8, L, k);

    float fade = vPixel.y >= fadeStart ? 1.0 : mix (0.15, 1.0, clamp (vPixel.y / max (fadeStart, 1.0), 0.0, 1.0));

    if (shape > 1.5 && shape < 2.5 && vParams.w < 0.5)
    {
        // Rock is drawn solid (normal blending): brightness lights the stone, alpha stays.
        c.rgb *= clamp (vColour.a * 1.25, 0.15, 2.5);
        c.a *= fade;
    }
    else
    {
        c.a *= vColour.a * fade;
    }

    gl_FragColor = vec4 (c.rgb, clamp (c.a, 0.0, 4.0));
}
)";

const LayerRegistration registration { LayerType::of<ElementTrailLayer> ("elementTrails", "Element trails") };
} // namespace

ElementTrailLayer::ElementTrailLayer() = default;

ParamSpecs ElementTrailLayer::getParamSpecs()
{
    return { ParamSpec::choice ("shape", "Shape", { "flame", "wave", "rock", "wisp", "crystal", "bolt" }, flame),
             ParamSpec::number ("width", "Width", 1.0f, 0.2f, 3.0f),
             ParamSpec::number ("brightness", "Brightness", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("motion", "Motion", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("speed", "Animation speed", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("glow", "Glow", 1.0f, 0.0f, 3.0f),
             ParamSpec::number ("lean", "Lean (wisp)", 1.0f, -3.0f, 3.0f),
             ParamSpec::colour ("tint", "Tint", { 1.0f, 1.0f, 1.0f, 1.0f }),
             ParamSpec::number ("tintAmount", "Tint amount", 0.0f, 0.0f, 1.0f),
             ParamSpec::colour ("edge", "Edge colour", { 0.55f, 0.06f, 0.02f, 1.0f }),
             ParamSpec::number ("fadeZone", "Fade zone", 0.4f, 0.0f, 1.0f) };
}

void ElementTrailLayer::applyParams (const LayerParams& p)
{
    shape = p.getChoice ("shape", flame);
    widthScale = p.getNumber ("width", 1.0f);
    brightness = p.getNumber ("brightness", 1.0f);
    motion = p.getNumber ("motion", 1.0f);
    speed = p.getNumber ("speed", 1.0f);
    glow = p.getNumber ("glow", 1.0f);
    lean = p.getNumber ("lean", 1.0f);
    tint = p.getColour ("tint");
    tintAmount = p.getNumber ("tintAmount", 0.0f);
    edge = p.getColour ("edge");
    fadeZone = p.getNumber ("fadeZone", 0.4f);
}

void ElementTrailLayer::contextCreated (juce::OpenGLContext& context)
{
    if (! batch.create (context, fragmentBody, "ElementTrailLayer"))
        return;

    auto* program = batch.getProgram();
    uTime = makeUniform (program, "time");
    uShape = makeUniform (program, "shape");
    uHot = makeUniform (program, "hot");
    uEdge = makeUniform (program, "edgeColour");
    uMotion = makeUniform (program, "motion");
    uGlow = makeUniform (program, "glow");
    uLean = makeUniform (program, "lean");
    uFadeStart = makeUniform (program, "fadeStart");
}

void ElementTrailLayer::contextClosing()
{
    for (auto* u : { &uTime, &uShape, &uHot, &uEdge, &uMotion, &uGlow, &uLean, &uFadeStart })
        *u = nullptr;

    batch.release();
}

float ElementTrailLayer::getSideReach() const noexcept
{
    switch (shape)
    {
        case flame:   return 1.6f + 0.7f * motion + 1.6f * glow;
        case wave:    return 1.4f + 0.8f * motion + 1.6f * glow;
        case rock:    return 1.6f + 0.25f * motion + 1.2f * glow;
        case wisp:    return 1.5f + 2.4f * motion + 3.0f * std::abs (lean);
        case crystal: return 1.3f + 1.5f * glow;
        case bolt:    return 0.8f + 1.1f * motion + 2.6f * glow;
        default:      break;
    }

    return 2.0f;
}

float ElementTrailLayer::getCapAbove() const noexcept
{
    switch (shape)
    {
        case flame: return 7.0f;
        case wave:  return 1.2f + 1.0f * glow;
        case wisp:  return 2.0f;
        case bolt:  return 2.0f;
        default:    break;
    }

    return 0.8f;
}

void ElementTrailLayer::render (const FrameContext& frame)
{
    const auto& layout = frame.layout;
    const auto area = layout.getBounds();
    clock += frame.deltaTime * speed;

    tracker.update (frame.keyboard, layout.getLowestNote(), layout.getHighestNote());

    if (area.isEmpty() || area.getY() <= 0.0f)
        return;

    const auto keyTop = area.getY();
    const auto pixelsPerSecond = juce::jmax (1.0f, frame.settings.noteSpeed * frame.scale);

    // A trail is gone once its bottom (plus the flame tongues above it) has left the view.
    const auto margin = 60.0f * frame.scale;
    tracker.removeEndedBefore (frame.time - (double) ((keyTop + margin) / pixelsPerSecond));

    for (const auto& trail : tracker)
        addTrail (trail, frame, keyTop, pixelsPerSecond);

    if (batch.isEmpty() || ! batch.use (frame.view.getWidth(), frame.view.getHeight()))
    {
        batch.clear();
        return;
    }

    if (shape == rock)
        glBlendFunc (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);   // solid stone
    else
        glBlendFunc (GL_SRC_ALPHA, GL_ONE);                   // light adds up

    const auto& hot = frame.settings.theme.hot;
    uTime->set ((GLfloat) std::fmod (clock, 1000.0));
    uShape->set ((GLfloat) shape);
    uHot->set (hot.r, hot.g, hot.b);
    uEdge->set (edge.r, edge.g, edge.b);
    uMotion->set (motion);
    uGlow->set (glow);
    uLean->set (lean);
    uFadeStart->set (keyTop * fadeZone);
    batch.draw();
}

void ElementTrailLayer::addTrail (const NoteTrail& trail, const FrameContext& frame, float keyTop, float pixelsPerSecond)
{
    const auto& layout = frame.layout;
    const auto key = layout.getKeyBounds (trail.note);

    if (key.isEmpty())
        return;

    const auto yAt = [&] (double t)
    {
        return keyTop - (float) juce::jmax (0.0, frame.time - t) * pixelsPerSecond;
    };

    using PedalDisplay = RenderSettings::PedalDisplay;
    const auto pedal = frame.settings.pedal;

    const auto bottom = (pedal == PedalDisplay::off && trail.released) ? yAt (trail.release)
                      : trail.ended                                    ? yAt (trail.end)
                                                                       : keyTop;
    const auto s = frame.scale;
    const bool black = KeyboardLayout::isBlackKey (trail.note);
    const auto keyWidth = black ? key.getWidth() : layout.getWhiteKeyWidth() * 0.82f;
    const auto halfWidth = juce::jmax (1.0f * s, 0.5f * keyWidth * (minWidthRatio + (1.0f - minWidthRatio) * trail.velocity) * widthScale);
    const auto capAbove = getCapAbove() * halfWidth;

    if (bottom + capAbove < 0.0f)
        return;

    auto top = yAt (trail.start);
    top = juce::jmin (top, bottom - minLengthLogical * s);

    const auto releaseY = (pedal == PedalDisplay::lines && trail.released)
                              ? juce::jlimit (top, bottom, yAt (trail.release))
                              : bottom;

    const auto alpha = (minBrightness + (1.0f - minBrightness) * trail.velocity) * brightness;
    const auto cx = key.getCentreX();
    const auto seed = (float) std::fmod ((double) trail.note * 0.6180339 + std::fmod (trail.start, 97.0) * 0.371, 1.0);

    // Pedal-held stem (PedalDisplay::lines), from the finger release down to where the sound ended.
    if (bottom > releaseY + 0.5f)
    {
        const auto stemHalf = juce::jmax (1.0f * s, halfWidth * stemWidthRatio);
        const auto reach = 3.0f;
        const auto stemBottom = bottom >= keyTop - 0.5f ? bottom + stemHalf * 2.0f : bottom;
        const auto length = (stemBottom - releaseY) / stemHalf;
        const auto c = frame.settings.theme.sustained.withAlpha (alpha * 0.6f);
        batch.addRect ({ cx - reach * stemHalf, releaseY, 2.0f * reach * stemHalf, stemBottom - releaseY },
                       -reach, 0.0f, reach, length, c, { seed, length + 1.0f, trail.velocity, 1.0f });
    }

    if (releaseY <= top)
        return;

    // Still standing on the key: run the shape on under the keyboard, so it has no soft end there.
    const auto shapeBottom = releaseY >= keyTop - 0.5f ? releaseY + halfWidth * 1.5f : releaseY;
    const auto length = (shapeBottom - top) / halfWidth;
    const auto reach = getSideReach();
    const auto colour = frame.noteColours[static_cast<size_t> (trail.note)].interpolatedWith (tint, tintAmount);

    batch.addRect ({ cx - reach * halfWidth, top - capAbove, 2.0f * reach * halfWidth, shapeBottom - top + capAbove },
                   -reach, -capAbove / halfWidth, reach, length, colour.withAlpha (alpha),
                   { seed, length, trail.velocity, 0.0f });
}
} // namespace glitter::render
