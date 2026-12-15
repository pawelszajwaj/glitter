#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cstdint>

namespace glitter::audio
{
/** Lock-free single-producer / single-consumer stereo ring buffer that carries a copy of the
    plugin output from the main (ASIO) audio thread to the stream-copy device's audio thread
    (A-005).

    - allocate() (message thread) sizes the storage once; nothing allocates afterwards.
      It must not be called while either side is running.
    - Writer side (main audio thread): write(), setSourceFormat().
    - Reader side (copy device thread): getNumReady(), getSample(), advance().

    The read and write positions are free-running 32-bit counters; the capacity is a power of
    two so unsigned subtraction and masking handle wrap-around. If the reader falls behind and
    a block does not fit, the writer drops that whole block (counted) rather than overwrite
    data the reader may be using; the reader then resynchronises (see StreamCopyReader).
*/
class StreamCopyBuffer final
{
public:
    static constexpr int numChannels = 2;

    StreamCopyBuffer() = default;

    /** Message thread, neither side running. Rounds up to a power of two. Resets positions. */
    void allocate (int minCapacityFrames);

    int getCapacity() const noexcept                        { return static_cast<int> (capacity); }
    bool isAllocated() const noexcept                       { return capacity > 0; }

    //==============================================================================
    // Writer (one thread)

    /** Copies n frames (right may be nullptr = mono). Returns false (and drops the block) if
        it doesn't fit. Real-time safe. */
    bool write (const float* left, const float* right, int numFrames) noexcept;

    /** Writes n frames of silence (same rules as write()). */
    bool writeSilence (int numFrames) noexcept;

    /** The writer's sample rate and block size, read by the reader to set its resampling
        ratio and target fill. Any thread. */
    void setSourceFormat (double sampleRate, int blockSize) noexcept
    {
        sourceBlockSize.store (blockSize, std::memory_order_relaxed);
        sourceRate.store (sampleRate, std::memory_order_relaxed);
    }

    double getSourceRate() const noexcept                   { return sourceRate.load (std::memory_order_relaxed); }
    int getSourceBlockSize() const noexcept                 { return sourceBlockSize.load (std::memory_order_relaxed); }

    /** Frames dropped by the writer because the buffer was full (since allocate()). */
    uint32_t getNumDroppedFrames() const noexcept           { return droppedFrames.load (std::memory_order_relaxed); }

    //==============================================================================
    // Reader (one thread)

    /** Frames written and not yet consumed. */
    int getNumReady() const noexcept
    {
        const auto w = writePos.load (std::memory_order_acquire);
        const auto r = readPos.load (std::memory_order_relaxed);
        return static_cast<int> (w - r);
    }

    /** Sample of channel ch, `offset` frames after the read position. offset must be
        < getNumReady(). */
    float getSample (int channel, int offset) const noexcept
    {
        const auto r = readPos.load (std::memory_order_relaxed);
        const auto index = (r + static_cast<uint32_t> (offset)) & mask;
        return storage.getSample (channel, static_cast<int> (index));
    }

    /** Consumes n frames (n <= getNumReady()). */
    void advance (int numFrames) noexcept
    {
        const auto r = readPos.load (std::memory_order_relaxed);
        readPos.store (r + static_cast<uint32_t> (numFrames), std::memory_order_release);
    }

private:
    juce::AudioBuffer<float> storage;
    uint32_t capacity = 0;
    uint32_t mask = 0;

    std::atomic<uint32_t> writePos { 0 };
    std::atomic<uint32_t> readPos { 0 };
    std::atomic<uint32_t> droppedFrames { 0 };
    std::atomic<double> sourceRate { 0.0 };
    std::atomic<int> sourceBlockSize { 0 };

    bool reserve (int numFrames, uint32_t& start) noexcept;

    JUCE_DECLARE_NON_COPYABLE (StreamCopyBuffer)
};
} // namespace glitter::audio
