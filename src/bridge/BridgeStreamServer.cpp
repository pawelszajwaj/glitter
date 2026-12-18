#include "bridge/BridgeStreamServer.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace glitter::bridge
{
void BridgeStreamServer::reset() noexcept
{
    stream.requestsRead.store (stream.requestsWritten.load (std::memory_order_acquire), std::memory_order_release);
    std::memset (stream.ring, 0, sizeof (stream.ring));
    stream.worstTurnaroundMicros.store (0, std::memory_order_relaxed);
    stream.completedFrames.store (stream.submittedFrames.load (std::memory_order_relaxed), std::memory_order_release);
}

void BridgeStreamServer::writeToRing (std::uint32_t position, const float* left, const float* right, std::uint32_t numFrames) noexcept
{
    const auto offset = position % ringFrames;
    const auto first = std::min (numFrames, ringFrames - offset);
    const float* const inputs[] { left, right };

    for (int ch = 0; ch < 2; ++ch)
    {
        if (inputs[ch] != nullptr)
        {
            std::memcpy (stream.ring[ch] + offset, inputs[ch], first * sizeof (float));
            std::memcpy (stream.ring[ch], inputs[ch] + first, (numFrames - first) * sizeof (float));
        }
        else
        {
            std::memset (stream.ring[ch] + offset, 0, first * sizeof (float));
            std::memset (stream.ring[ch], 0, (numFrames - first) * sizeof (float));
        }
    }
}

bool BridgeStreamServer::renderNext (Source& source) noexcept
{
    const auto read = stream.requestsRead.load (std::memory_order_relaxed);

    if (read == stream.requestsWritten.load (std::memory_order_acquire))
        return false;

    const auto& request = stream.requests[read % numRequestSlots];
    const auto frames = std::min (request.numFrames, maxBlockFrames);

    // Blocks the client had to drop (queue full) leave a gap: silence, not old audio.
    const auto completed = stream.completedFrames.load (std::memory_order_relaxed);

    if (const auto gap = framesBetween (request.startFrame, completed); gap > 0)
        writeToRing (completed, nullptr, nullptr, std::min (static_cast<std::uint32_t> (gap), ringFrames));

    source.render (request.midi, std::min (request.numMidi, maxMidiPerRequest), scratch[0], scratch[1], frames);
    writeToRing (request.startFrame, scratch[0], scratch[1], frames);

    const auto now = std::chrono::duration_cast<std::chrono::nanoseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
    const auto micros = static_cast<std::uint32_t> (std::clamp<std::int64_t> ((now - request.submitNanos) / 1000, 0, 0xFFFFFFFF));
    auto worst = stream.worstTurnaroundMicros.load (std::memory_order_relaxed);

    while (micros > worst && ! stream.worstTurnaroundMicros.compare_exchange_weak (worst, micros, std::memory_order_relaxed))
    {
    }

    stream.completedFrames.store (request.startFrame + frames, std::memory_order_release);
    stream.requestsRead.store (read + 1, std::memory_order_release); // the client may reuse the slot from here on
    return true;
}
} // namespace glitter::bridge
