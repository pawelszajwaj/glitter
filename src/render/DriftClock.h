#pragma once

#include "Theme.h"

namespace glitter::render
{
/** Where the drift colouring (V-009) is, over time: a position in drift steps (see
    Theme::getDriftColourAtStep) that moves 1 / driftSeconds steps per second, a little faster
    while the playing is loud (Theme::driftReact).

    "Loud" is a smoothed rate of strikes weighted by velocity (time constant ~1.5 s), so the
    speed changes gradually and the colour never jumps. Logic only, no allocation; the
    Renderer advances it once per frame on the GL thread.
*/
class DriftClock
{
public:
    /** Moves the drift on by `deltaTime` seconds. `struckVelocity` is the sum of the
        velocities (0–1 each) of the notes struck since the previous call. */
    void advance (const Theme& theme, double deltaTime, float struckVelocity) noexcept;

    /** Drift position in steps, kept within one loop (0 .. Theme::getDriftLoopSteps()). */
    double getStep() const noexcept             { return step; }

    /** The current drift colour of `theme`. */
    Rgba getColour (const Theme& theme) const noexcept   { return theme.getDriftColourAtStep (step); }

    /** Smoothed loudness, 0 (silent) – 1 (loud, dense playing). */
    float getLoudness() const noexcept;

    /** Current speed relative to the steady pace: 1 when quiet, up to 1 + maxReactBoost. */
    float getSpeed (const Theme& theme) const noexcept;

    void reset() noexcept                       { step = 0.0; level = 0.0f; }

    static constexpr float maxReactBoost = 2.0f;      // driftReact 1 + loud: 3x the pace
    static constexpr float smoothingSeconds = 1.5f;
    static constexpr float loudLevel = 6.0f;          // velocity per second that counts as loud

private:
    double step = 0.0;
    float level = 0.0f;   // smoothed velocity per second
};
} // namespace glitter::render
