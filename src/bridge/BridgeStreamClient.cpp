#include "bridge/BridgeStreamClient.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

namespace glitter::bridge
{
namespace
{
std::int64_t nowNanos() noexcept
{
    return std::chrono::duration_cast<std::chrono::nanoseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
}
} // namespace

void BridgeStreamClient::prepare (std::uint32_t blockSize, double sampleRate) noexcept
{
    latency = std::clamp (blockSize, 1u, maxBlockFrames);
    maxWaitNanos = sampleRate > 0.0 ? std::min<std::int64_t> (static_cast<std::int64_t> (0.25e9 * latency / sampleRate), 1000000) : 0;
    lastWasLate = false;
    position = stream.submittedFrames.load (std::memory_order_relaxed);
    request = nullptr;
    numMidi = 0;
    lateBlocks = 0;
    waitedBlocks = 0;
    droppedRequests = 0;
    blocks = 0;
}

void BridgeStreamClient::beginBlock() noexcept
{
    const auto written = stream.requestsWritten.load (std::memory_order_relaxed);
    const auto read = stream.requestsRead.load (std::memory_order_acquire);

    request = written - read < numRequestSlots ? &stream.requests[written % numRequestSlots] : nullptr;
    numMidi = 0;

    if (request != nullptr && notesWereLost)
    {
        constexpr std::uint8_t allNotesOff[] { 0xB0, 123, 0 }, pedalUp[] { 0xB0, 64, 0 };
        notesWereLost = false;
        addMidi (0, allNotesOff, 3);
        addMidi (0, pedalUp, 3);
    }
}

void BridgeStreamClient::addMidi (std::uint32_t frame, const std::uint8_t* bytes, int size) noexcept
{
    if (size < 1 || size > 3)
        return; // SysEx: SQ8L gets only notes and controllers from Glitter

    if (request == nullptr || numMidi >= maxMidiPerRequest)
    {
        notesWereLost = true;
        return;
    }

    auto& m = request->midi[numMidi++];
    m.frame = static_cast<std::uint16_t> (std::min (frame, maxBlockFrames - 1));
    m.size = static_cast<std::uint8_t> (size);
    m.bytes[0] = bytes[0];
    m.bytes[1] = size > 1 ? bytes[1] : std::uint8_t { 0 };
    m.bytes[2] = size > 2 ? bytes[2] : std::uint8_t { 0 };
}

bool BridgeStreamClient::submit (std::uint32_t numFrames) noexcept
{
    const auto frames = std::min (numFrames, latency);
    const bool queued = request != nullptr;

    submittedStart = position;
    position += frames;

    if (queued)
    {
        request->submitNanos = nowNanos();
        request->startFrame = submittedStart;
        request->numFrames = frames;
        request->numMidi = numMidi;
        request = nullptr;

        stream.submittedFrames.store (position, std::memory_order_relaxed);
        stream.requestsWritten.store (stream.requestsWritten.load (std::memory_order_relaxed) + 1, std::memory_order_release);
    }
    else
    {
        notesWereLost = true; // even without notes in this block: held keys may be released by now
        droppedRequests.fetch_add (1, std::memory_order_relaxed);
        stream.submittedFrames.store (position, std::memory_order_relaxed);
    }

    return queued;
}

bool BridgeStreamClient::waitFor (std::uint32_t endFrame) const noexcept
{
    const auto giveUp = nowNanos() + maxWaitNanos;

    while (nowNanos() < giveUp)
    {
        std::this_thread::yield();

        if (framesBetween (stream.completedFrames.load (std::memory_order_acquire), endFrame) >= 0)
            return true;
    }

    return false;
}

void BridgeStreamClient::readOutput (float* left, float* right, std::uint32_t numFrames) noexcept
{
    const auto frames = std::min (numFrames, latency);
    const auto start = submittedStart - latency;
    float* const outputs[] { left, right };
    bool ready = framesBetween (stream.completedFrames.load (std::memory_order_acquire), start + frames) >= 0;

    if (! ready && ! lastWasLate)
    {
        ready = waitFor (start + frames);
        waitedBlocks.fetch_add (1, std::memory_order_relaxed);
    }

    if (ready)
    {
        const auto offset = start % ringFrames;
        const auto first = std::min (frames, ringFrames - offset);

        for (int ch = 0; ch < 2; ++ch)
        {
            std::memcpy (outputs[ch], stream.ring[ch] + offset, first * sizeof (float));
            std::memcpy (outputs[ch] + first, stream.ring[ch], (frames - first) * sizeof (float));
        }
    }
    else
    {
        for (auto* out : outputs)
            std::memset (out, 0, frames * sizeof (float));

        lateBlocks.fetch_add (1, std::memory_order_relaxed);
    }

    for (auto* out : outputs)
        std::memset (out + frames, 0, (numFrames - frames) * sizeof (float));

    lastWasLate = ! ready;
    blocks.fetch_add (1, std::memory_order_relaxed);
}
} // namespace glitter::bridge
