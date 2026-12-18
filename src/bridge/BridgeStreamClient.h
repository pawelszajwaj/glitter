#pragma once

#include "bridge/BridgeProtocol.h"

namespace glitter::bridge
{
/** Glitter's end of the audio stream. beginBlock() to readOutput() run on the audio thread:
    no locks, no allocation, and at most one very short, capped wait (below).

    Hand-off: one block of pipelining. Each block is queued for the helper, and the block that
    was queued one buffer length earlier is played. So the helper has a whole buffer length to
    answer, and the added latency is constant: the prepared block size.

    The exception: devices sometimes ask for two blocks back to back (after a scheduling
    hiccup), and then the helper has had no time at all. Only if the block isn't there yet does
    readOutput() wait for it, for at most a quarter of a block and never more than 1 ms. The
    helper normally answers in 0.1 - 0.3 ms. After a late block there is no more waiting until
    the helper has caught up, so a hung helper costs one short wait, not one per block.

    If the helper hasn't finished in time, the block is silent and counted as late. Positions
    keep running, so the stream is back in step, with the same latency, as soon as the helper
    has caught up. If the helper stops for so long that the request queue is full, blocks (and
    their notes) are dropped, and the next block that fits starts with all-notes-off and pedal
    up, so nothing can hang.
*/
class BridgeStreamClient final
{
public:
    explicit BridgeStreamClient (BridgeStream& sharedStream) noexcept : stream (sharedStream) {}

    /** Not while a block may be in work. blockSize is also the added latency. */
    void prepare (std::uint32_t blockSize, double sampleRate) noexcept;

    std::uint32_t getLatencyFrames() const noexcept     { return latency; }

    /** Starts a block's MIDI list; then addMidi() in time order, submit(), readOutput(). */
    void beginBlock() noexcept;
    void addMidi (std::uint32_t frame, const std::uint8_t* bytes, int size) noexcept;

    /** Queues the block (numFrames <= prepared block size). Returns true if it was queued:
        signal the helper then. */
    bool submit (std::uint32_t numFrames) noexcept;

    /** Fills left/right with the delayed output, for the numFrames just submitted. */
    void readOutput (float* left, float* right, std::uint32_t numFrames) noexcept;

    // Statistics; any thread.
    std::uint32_t getLateBlocks() const noexcept        { return lateBlocks.load (std::memory_order_relaxed); }
    std::uint32_t getDroppedRequests() const noexcept   { return droppedRequests.load (std::memory_order_relaxed); }
    std::uint32_t getWaitedBlocks() const noexcept      { return waitedBlocks.load (std::memory_order_relaxed); }
    std::uint32_t getBlocks() const noexcept            { return blocks.load (std::memory_order_relaxed); }
    std::uint32_t takeWorstTurnaroundMicros() noexcept  { return stream.worstTurnaroundMicros.exchange (0, std::memory_order_relaxed); }

private:
    BridgeStream& stream;
    std::uint32_t latency = 0;
    std::int64_t maxWaitNanos = 0;
    std::uint32_t position = 0;             // of the next block
    std::uint32_t submittedStart = 0;       // of the block submit() took
    bool lastWasLate = false;
    std::uint32_t numMidi = 0;
    RenderRequest* request = nullptr;       // the slot being filled; nullptr = queue full
    bool notesWereLost = false;

    bool waitFor (std::uint32_t endFrame) const noexcept;

    Atomic32 lateBlocks { 0 }, waitedBlocks { 0 }, droppedRequests { 0 }, blocks { 0 };
};
} // namespace glitter::bridge
