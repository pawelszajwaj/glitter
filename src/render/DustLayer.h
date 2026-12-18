#pragma once

#include "ColourHistory.h"
#include "DustField.h"
#include "DustHaze.h"
#include "RenderLayer.h"
#include "SpriteBatch.h"

#include <array>
#include <cstdint>
#include <memory>

namespace glitter::render
{
/** Fine lingering glitter (V-011, calm look). Where a note meets the keys a little dust
    appears: a small puff at the strike (amount × velocity) and a few motes per second while
    the note is held. Motes start almost still, drift slowly up with a soft swirl and a
    side-to-side wave, twinkle, and fade out after a few seconds. Nothing bursts.

    Colour: the note's colour at its strike (`frame.noteColours`), slightly lighter, kept for
    the life of the mote. Pedal down makes dust linger 1.5× longer. Scaled by the setup's
    particle amount. Fixed-size pool, drawn as additive soft points.

    Layer type "dust". Parameters:
      amount 0–3 (1)          how much dust;  size 0.3–3 (1) mote size (1 ≈ 1–3 px)
      life   0.5–8 s (3)      how long a mote lingers;  rise 0–150 px/s (50) upward drift
      curl   0–3 (1)          slow swirl;  sway 0–3 (0.5) side-to-side wave
      twinkle 0–1 (0.5)       sparkle;  brightness 0–3 (1)
      heldColumn (off)        a faint column of dust above a held note
      react 0–2 (0)           V-013: follows FrameContext::loudness: less, dimmer dust in quiet
                              passages, more and brighter in loud ones (0 = steady)
    V-019 (all 0 = the V-011 look):
      wisp 0–1 (0)            grains of one strike rise along a shared, slowly bending path at
                              slightly different speeds, so they string out into thin curved wisps
      sparkle 0–1 (0)         brightness spread: a few bright white-hot grains among fainter ones
      trail 0–1 (0)           short tails behind the bright grains (and longer on streaks)
      streaks 0–1 (0)         now and then a strike flicks out a bright grain with a curved tail
      haze 0–1 (0)            a faint soft glow where the dust is dense
      colourLag 0–20 s (0)    dust takes the drift colour from this long ago (0 = the note's colour)
*/
class DustLayer final : public RenderLayer
{
public:
    DustLayer();

    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void contextCreated (juce::OpenGLContext&) override;
    void render (const FrameContext& frame) override;
    void contextClosing() override;

private:
    float amount = 1.0f, size = 1.0f, life = 3.0f, rise = 50.0f, curl = 1.0f, sway = 0.5f,
          twinkle = 0.5f, brightness = 1.0f, react = 0.0f;
    float wisp = 0.0f, sparkle = 0.0f, trail = 0.0f, streaks = 0.0f, haze = 0.0f, colourLag = 0.0f;
    bool heldColumn = false;

    std::unique_ptr<DustField> field = std::make_unique<DustField>();   // ~230 KB: on the heap, once
    std::unique_ptr<DustHaze> hazeGrid = std::make_unique<DustHaze>();
    std::unique_ptr<ColourHistory> colourHistory = std::make_unique<ColourHistory>();
    std::array<Rgba, 4> historyPalette {};   // the theme colours colourHistory was recorded with
    Theme::NoteColouring historyColouring = Theme::NoteColouring::gradient;
    // Every grain, two tail pieces per trailing grain, and the haze cells.
    SpriteBatch sprites { DustField::capacity * 3 + DustHaze::columns * DustHaze::rows };
    juce::Random random;

    std::array<std::uint32_t, 128> seenPressCount {};
    std::array<Rgba, 128> strikeColour {};
    std::array<float, 128> heldDebt {}, columnDebt {};
    std::array<float, 128> wispHeading {}, wispBend {}, wispPhase {};   // V-019: the path of this strike's wisp
    float ageRate = 1.0f;   // eased towards 1 / 1.5 while the pedal is down

    void emit (const FrameContext& frame);
    void spawnMote (float x, float y, float vx, float vy, float lifeSeconds, float bright,
                    float freedom, const Rgba& colour, float s, size_t key, bool onWisp);
    void spawnStreak (float x, float y, float velocity, const Rgba& colour, float s, size_t key);
    void drawHaze (const FrameContext& frame);

    float rand (float lo, float hi) noexcept { return lo + (hi - lo) * random.nextFloat(); }
};
} // namespace glitter::render
