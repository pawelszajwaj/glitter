#pragma once

#include "RenderLayer.h"
#include "BoltPath.h"
#include "ElementQuadBatch.h"
#include "core/KeyboardState.h"

#include <array>
#include <cstdint>

namespace glitter::render
{
/** One-off effects where a key is struck (V-003).

    Styles:
      flare    a plume of heat licks up from the key and dies down              (fire)
      ripple   rings spread out over the keyboard's edge like on water          (water)
      quake    a shock of dust runs along the keyboard both ways, a glowing crack (earth)
      swirl    a spiral eddy spins up and drifts downwind                        (air)
      frost    frost crystals spread along the keyboard while the note sounds,
               then melt                                                         (ice)
      bolt     a jagged lightning bolt from the top of the screen to the key; it
               re-strikes once, leaves an afterglow, hard hits flash the screen  (lightning)

    Velocity sets size, brightness and how long it lasts. Frost follows the pedal
    (RenderSettings::pedal: off = melts when the finger lifts). Fixed event pool (oldest is
    replaced when full), quads into a batch sized once: no per-frame allocation.

    Layer type "elementStrike". Parameters: style, size 0.2–3, duration 0.2–3,
    brightness 0–3, tint colour + tintAmount 0–1 (blend the note colours towards it),
    accent colour (bolt afterglow and flash), flash on/off, flashThreshold 0–1 (velocity a
    strike needs to flash), afterglow 0–2, minVelocity 0–1 (softer strikes make nothing),
    wind -3–3 (swirl drift).
*/
class ElementStrikeLayer final : public RenderLayer
{
public:
    enum Style { flare, ripple, quake, swirl, frost, bolt };

    ElementStrikeLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    struct Strike
    {
        int note = 0;
        std::uint32_t pressCount = 0;
        float x = 0.0f, velocity = 0.0f, seed = 0.0f;
        float age = 0.0f, life = 1.0f;
        float heldFor = 0.0f;        // frost: seconds the note sounded (it grows meanwhile)
        bool sounding = false;       // frost: note still sounding
        bool restruck = false;       // bolt: second stroke done
        Rgba colour;
        BoltPath path;
    };

    static constexpr int maxStrikes = 96;

    int style = ripple;
    float sizeScale = 1.0f, durationScale = 1.0f, brightness = 1.0f, tintAmount = 0.0f;
    float flashThreshold = 0.7f, afterglow = 1.0f, minVelocity = 0.0f, wind = 1.0f;
    bool flashOn = true;
    Rgba tint, accent;

    std::array<Strike, maxStrikes> strikes {};
    int numStrikes = 0;
    float flashLevel = 0.0f;
    double clock = 0.0;
    std::uint32_t boltCounter = 0;
    std::array<std::uint32_t, 128> seenPressCount {};

    ElementQuadBatch batch { maxStrikes * BoltPath::maxSegments + 8 };
    std::unique_ptr<juce::OpenGLShaderProgram::Uniform> uTime, uHot, uAccent;

    void listen (const FrameContext& frame);
    void start (int note, const KeyboardState::Key& key, const FrameContext& frame);
    void advance (const FrameContext& frame);
    void addQuads (const FrameContext& frame);
    void addBolt (const Strike&, const FrameContext&, float keyTop);
    float getLife (float velocity) const noexcept;
};
} // namespace glitter::render
