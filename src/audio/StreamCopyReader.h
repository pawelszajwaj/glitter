#pragma once

#include "audio/StreamCopyBuffer.h"

#include <atomic>

namespace glitter::audio
{
/** Reader side of the stream copy (A-005): runs in the copy device's audio callback, pulls
    frames out of a StreamCopyBuffer and writes them to the device, coping with a different
    sample rate / block size and with the two devices' clocks drifting apart.

    How drift is handled (deliberately simple):
    - Linear-interpolation resampler. Its step is sourceRate / deviceRate, nudged by a small
      correction (at most +-maxCorrection, 0.5 % = ~9 cents, inaudible on a stream) that
      steers the buffer fill towards a target level (proportional control on a low-passed
      fill measurement). The two clocks' real drift is a few hundred ppm at most, so the
      correction never gets near its limit in normal use.
    - Start / after an underrun: silence until the fill reaches the target, then a short
      fade-in.
    - Underrun (the writer stopped or fell behind): the last output value fades to zero over
      fadeFrames, then pure silence. Never stale or garbage data.
    - Far too much buffered (the reader was stalled, or the writer restarted): fade out,
      drop the excess so the fill is back at the target, fade in.

    The extra latency of the copy is roughly the target fill: max(targetMs, two blocks of
    each device), typically 30-40 ms plus the copy device's own output latency.

    prepare() is called before the device starts (no allocation in process()).
*/
class StreamCopyReader final
{
public:
    explicit StreamCopyReader (StreamCopyBuffer& bufferToRead) : buffer (bufferToRead) {}

    static constexpr double targetMs = 30.0;
    static constexpr double maxCorrection = 0.005;
    static constexpr double correctionPerUnitError = 0.01; // at fill = 2 x target: +1 % (clamped)
    static constexpr double fillSmoothingSeconds = 0.5;
    static constexpr int fadeFrames = 64;

    /** Copy device thread (or before it starts). */
    void prepare (double deviceSampleRate, int deviceBlockSize) noexcept;

    /** Copy device thread. Writes numFrames to every output channel (stereo copy to the
        first two, mono device gets the mix, others silent). Real-time safe. */
    void process (float* const* outputs, int numOutputChannels, int numFrames) noexcept;

    /** Linear gain for the copy (0 = mute). Any thread. */
    void setGain (float newGain) noexcept           { gain.store (newGain, std::memory_order_relaxed); }
    float getGain() const noexcept                  { return gain.load (std::memory_order_relaxed); }

    // --- Metering / status, any thread ---
    float getAndResetPeak() noexcept                { return peak.exchange (0.0f, std::memory_order_relaxed); }
    int getAndResetUnderruns() noexcept             { return underruns.exchange (0, std::memory_order_relaxed); }
    int getAndResetResyncs() noexcept               { return resyncs.exchange (0, std::memory_order_relaxed); }
    /** True while frames are being played from the buffer (not waiting / underrun). */
    bool isRunning() const noexcept                 { return running.load (std::memory_order_relaxed); }
    /** Smoothed fill level, in milliseconds of source audio. */
    double getFillMs() const noexcept               { return fillMs.load (std::memory_order_relaxed); }
    /** Current resampling correction (relative, e.g. 0.0002 = +200 ppm). */
    double getCorrection() const noexcept           { return correctionOut.load (std::memory_order_relaxed); }

    /** Target fill for the given formats, in source frames. */
    static double computeTargetFrames (double sourceRate, int sourceBlock, double step, int deviceBlock) noexcept;

private:
    StreamCopyBuffer& buffer;

    double deviceRate = 48000.0;
    int deviceBlock = 480;

    enum class State { waiting, running };
    State state = State::waiting;

    double position = 0.0;          // fractional read offset from the buffer's read position
    double smoothedFill = 0.0;
    double envelope = 0.0;          // fade in/out of the playing signal
    double envelopeTarget = 0.0;
    bool jumpPending = false;       // resync once the fade-out reaches zero
    float lastOut[2] {};            // for the underrun tail
    double tailGain = 0.0;
    float currentGain = 1.0f;       // smoothed towards `gain`

    std::atomic<float> gain { 1.0f };
    std::atomic<float> peak { 0.0f };
    std::atomic<int> underruns { 0 };
    std::atomic<int> resyncs { 0 };
    std::atomic<bool> running { false };
    std::atomic<double> fillMs { 0.0 };
    std::atomic<double> correctionOut { 0.0 };

    JUCE_DECLARE_NON_COPYABLE (StreamCopyReader)
};
} // namespace glitter::audio
