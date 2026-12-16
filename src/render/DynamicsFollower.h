#pragma once

namespace glitter::render
{
/** How loud the playing is right now, smoothed, and how far the sustain pedal is "in"
    (V-013). The Renderer updates it once per frame and passes the values to every layer in
    FrameContext::loudness / FrameContext::pedal, so glow, dust, the keyboard rim... can follow
    the music without each layer measuring it again.

    Loudness 0–1:
      - strikes are counted as a rate of velocity per second (a leaky sum, ~0.6 s memory),
        plus a small share for notes still sounding (a held loud chord keeps some level);
      - that is mapped to 0–1 with a soft curve (1 - e^-x): one quiet note now and then
        stays near 0, dense loud playing approaches 1, nothing ever clips hard;
      - the result is smoothed: after playing stops it is still ~70 % after 1 s, ~30 % after
        2 s, ~10 % after 3 s (the strike memory and the smoothing together); it rises to most
        of the way in ~1 s. Nothing flashes with single notes or drops out between phrases.
    Pedal 0–1: the pedal state eased over ~0.25 s (no jump when it goes down or up).

    Logic only: no allocation, no OpenGL, no locks; GL thread (or a test) only.
*/
class DynamicsFollower
{
public:
    /** Moves on by `deltaTime` seconds.
        struckVelocity:   sum of the velocities (0–1 each) of the notes struck since the last call
        soundingVelocity: sum of the velocities of the notes sounding now (held or sustained)
        pedalDown:        sustain pedal state now */
    void update (double deltaTime, float struckVelocity, float soundingVelocity, bool pedalDown) noexcept;

    /** Smoothed loudness, 0 (silent) – 1 (loud, dense playing). */
    float getLoudness() const noexcept   { return loudness; }

    /** Pedal, eased: 0 = up, 1 = down. */
    float getPedal() const noexcept      { return pedal; }

    /** The unsmoothed level loudness is moving towards (for tests and the debug log). */
    float getTarget() const noexcept     { return target; }

    void reset() noexcept                { rate = loudness = pedal = target = 0.0f; }

    // Tuning (seconds, velocity units).
    static constexpr float rateMemory = 0.6f;       // strike-rate leaky sum time constant
    static constexpr float loudRate = 5.0f;         // velocity per second that maps to ~0.63
    static constexpr float soundingShare = 0.06f;   // per unit of sounding velocity
    static constexpr float attackSeconds = 0.4f;
    static constexpr float releaseSeconds = 0.8f;
    static constexpr float pedalSeconds = 0.25f;

private:
    float rate = 0.0f;       // velocity per second, leaky
    float target = 0.0f;
    float loudness = 0.0f;
    float pedal = 0.0f;
};
} // namespace glitter::render
