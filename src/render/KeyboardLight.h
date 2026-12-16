#pragma once

#include "Rgba.h"

namespace glitter::render
{
/** V-012: the maths behind the keyboard's rim line and soft key glow, logic only (no GL),
    unit-tested. KeyboardLayer draws with it.

    Sizes are in "rim units": 1 unit = 1 px on a 1080-pixel-high window (see unitPixels()).
*/
struct KeyboardLight
{
    static constexpr float rimLineUnits = 2.0f;    // the bright line along the top of the keys
    static constexpr float rimGlowUnits = 10.0f;   // its soft glow above, into the scene
    static constexpr float rimBase = 0.55f;        // rim brightness with no key lit (rimStrength 1)
    static constexpr float rimLift = 0.9f;         // extra brightness right above a fully lit key
    static constexpr float rimSpreadKeys = 0.9f;   // how far (white-key widths) a lit key brightens the rim
    static constexpr float spillKeys = 0.5f;       // key glow spill into the neighbours, white-key widths

    /** Pixels per rim unit: the larger of the DPI scale and the window height / 1080. */
    static float unitPixels (float scale, float viewHeight) noexcept;

    /** How the music scales the rim (V-013 `loudness`): react 0 = steady, react 1 = x0.4 quiet
        .. x1.6 loud (same curve as the dust layer). Never below 0.1. */
    static float musicFactor (float react, float loudness) noexcept;

    /** How much a key lit at `amount` brightens the rim at distance `dx` (pixels) from its
        centre: a soft bell, `amount` at the centre, ~0 beyond 2 × spread. */
    static float rimBoost (float dx, float spread, float amount) noexcept;

    /** Adds up several lit keys' boosts without ever passing 1.5 (stays soft under chords). */
    static float combineBoosts (float sum) noexcept;

    /** Pale, near-white light tinted with `colour` (tint 0 = white, 1 = the colour). Opaque. */
    static Rgba paleTint (Rgba colour, float tint) noexcept;

    /** Spill falloff across the neighbour: t = 0 at the lit key's edge, 1 at the far end.
        Eased (1 → 0, flat at both ends) so no hard edge shows. */
    static float spillFalloff (float t) noexcept;

    /** Brightness to draw additively: colour × intensity, alpha 1 (intensity 0 → black). */
    static Rgba scaled (Rgba colour, float intensity) noexcept;
};
} // namespace glitter::render
