#include "LightningLayer.h"

#include "LayerRegistry.h"
#include "QuadBatch.h"

#include <cmath>

namespace glitter::render
{
namespace
{
const LayerRegistration registration { LayerType::of<LightningLayer> ("lightning", "Lightning") };
} // namespace

LightningLayer::LightningLayer() = default;

ParamSpecs LightningLayer::getParamSpecs()
{
    return { ParamSpec::number ("threshold", "Bolt from velocity", 0.55f, 0.0f, 1.0f),
             ParamSpec::number ("flash", "Sky flash", 1.0f, 0.0f, 2.0f),
             ParamSpec::number ("forks", "Forks", 3.0f, 0.0f, 6.0f),
             ParamSpec::number ("width", "Bolt width", 1.0f, 0.3f, 3.0f),
             ParamSpec::number ("jagged", "Jaggedness", 0.3f, 0.05f, 0.6f),
             ParamSpec::colour ("colour", "Bolt colour", { 0.82f, 0.85f, 1.0f, 1.0f }),
             ParamSpec::number ("noteColour", "Note colour in the bolt", 0.35f, 0.0f, 1.0f),
             ParamSpec::number ("ambient", "Distant lightning", 1.0f, 0.0f, 2.0f),
             ParamSpec::number ("top", "Bolts start at", 0.05f, 0.0f, 0.8f) };
}

void LightningLayer::applyParams (const LayerParams& p)
{
    threshold = p.getNumber ("threshold", 0.55f);
    flash = p.getNumber ("flash", 1.0f);
    forks = juce::roundToInt (p.getNumber ("forks", 3.0f));
    width = p.getNumber ("width", 1.0f);
    jagged = p.getNumber ("jagged", 0.3f);
    colour = p.getColour ("colour");
    noteColour = p.getNumber ("noteColour", 0.35f);
    ambient = p.getNumber ("ambient", 1.0f);
    top = p.getNumber ("top", 0.05f);
}

void LightningLayer::contextCreated (juce::OpenGLContext& context)   { sprites.create (context); }
void LightningLayer::contextClosing()                                 { sprites.release(); }

float LightningLayer::flicker (float age) noexcept
{
    // Strike, a dip, a re-strike, then fading out.
    if (age < 0.06f)  return 1.0f;
    if (age < 0.11f)  return 0.25f;
    if (age < 0.17f)  return 0.9f;
    return juce::jmax (0.0f, 0.6f * (1.0f - (age - 0.17f) / (boltLife - 0.17f)));
}

void LightningLayer::launch (const WeatherInput::Strike& strike, const FrameContext& frame)
{
    // Reuse the oldest slot.
    auto* slot = &bolts[0];

    for (auto& b : bolts)
        if (b.age > slot->age)
            slot = &b;

    const float ground = input.getGround();
    const float w = frame.view.getWidth();
    const float startX = juce::jlimit (0.0f, w, strike.x + (random.nextFloat() - 0.5f) * w * 0.3f);
    const float startY = ground * top;

    slot->shape.generate (startX, startY, strike.x, ground, jagged, forks, (std::uint32_t) random.nextInt() | 1u);
    slot->age = 0.0f;
    slot->strength = 0.6f + 0.4f * strike.velocity;
    slot->x = strike.x;
    slot->colour = colour.interpolatedWith (strike.colour.withAlpha (1.0f), noteColour);
    flashLevel = juce::jmin (1.0f, flashLevel + 0.5f * slot->strength);
}

void LightningLayer::render (const FrameContext& frame)
{
    input.update (frame);

    const auto dt = (float) frame.deltaTime;
    const float s = frame.scale;
    const float w = frame.view.getWidth(), h = frame.view.getHeight();
    const float ground = input.getGround();

    if (ground <= 1.0f)
        return;

    boltCooldown -= dt;

    // The hardest strike of the frame calls a bolt (at most one every 80 ms).
    int best = -1;

    for (int i = 0; i < input.getNumStrikes(); ++i)
        if (input.getStrike (i).velocity >= threshold && (best < 0 || input.getStrike (i).velocity > input.getStrike (best).velocity))
            best = i;

    if (best >= 0 && boltCooldown <= 0.0f)
    {
        launch (input.getStrike (best), frame);
        boltCooldown = 0.08f;
    }

    // Distant sheet lightning: random flickers in the clouds, rarer while playing.
    if (ambient > 0.0f)
    {
        sheetTimer -= dt * ambient * (1.0f - 0.7f * input.getActivity());

        if (sheetTimer <= 0.0f)
        {
            sheetTimer = 3.0f + random.nextFloat() * 9.0f;
            sheetLevel = 0.5f + 0.5f * random.nextFloat();
            sheetX = random.nextFloat();
        }
    }

    sheetLevel *= std::exp (-dt / 0.25f);

    for (auto& b : bolts)
    {
        if (! b.active())
            continue;

        b.age += dt;

        if (! b.active())
            continue;

        const float f = flicker (b.age) * b.strength;
        const float bw = width * s;

        for (const auto& seg : b.shape)
        {
            const float a = f * seg.bright;
            const float sw = juce::jmax (0.6f, seg.width);
            sprites.addStreak (seg.x0, seg.y0, seg.x1, seg.y1, 10.0f * bw * sw, b.colour.withAlpha (0.22f * a));
            sprites.addStreak (seg.x0, seg.y0, seg.x1, seg.y1, 3.0f * bw * sw, b.colour.withAlpha (a), 1.0f);
        }

        // Where it lands: a burst of light on the key.
        sprites.addSpot (b.x, ground, 60.0f * s * b.strength, 26.0f * s * b.strength, b.colour.withAlpha (0.8f * f), 1.0f);
        sprites.addSpot (b.x, ground, 180.0f * s, 60.0f * s, b.colour.withAlpha (0.25f * f));
    }

    // Sheet lightning glow in the clouds.
    if (sheetLevel > 0.01f)
    {
        const float fl = sheetLevel * (0.6f + 0.4f * std::sin ((float) frame.time * 53.0f));
        sprites.addSpot (sheetX * w, ground * 0.2f, w * 0.35f, ground * 0.25f, colour.withAlpha (0.18f * fl * ambient));
    }

    sprites.flush (w, h, true);

    // Sky flash: the whole sky lights up, strongest at the top.
    flashLevel *= std::exp (-dt / 0.12f);

    float strongest = 0.0f;

    for (const auto& b : bolts)
        if (b.active())
            strongest = juce::jmax (strongest, flicker (b.age) * b.strength);

    const float level = juce::jmin (1.0f, (0.35f * flashLevel + 0.65f * strongest) * flash);

    if (level > 0.005f)
    {
        juce::gl::glBlendFunc (juce::gl::GL_SRC_ALPHA, juce::gl::GL_ONE);   // additive; the Renderer flushes the quads next
        frame.quads.addVerticalGradient ({ 0.0f, 0.0f, w, ground }, colour.withAlpha (0.16f * level), colour.withAlpha (0.03f * level));
    }
}
} // namespace glitter::render
