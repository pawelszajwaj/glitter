#pragma once

#include <cstdint>

namespace glitter::render
{
/** Debug aid: counts heap allocations made by the render thread while a frame is drawn,
    to check the "no per-frame allocation in steady state" rule.

    Works in MSVC Debug builds (CRT allocation hook); elsewhere isAvailable() is false and
    everything is a no-op. Only allocations through the C runtime heap are seen (operator new,
    malloc); the GL driver's own memory is not.
*/
class FrameAllocationCounter
{
public:
    FrameAllocationCounter();
    ~FrameAllocationCounter();

    static bool isAvailable() noexcept;

    /** Start / stop counting allocations made by the calling thread. */
    void beginFrame() noexcept;
    void endFrame() noexcept;

    /** Allocations counted since the last call, then resets. */
    std::uint64_t takeCount() noexcept;

    FrameAllocationCounter (const FrameAllocationCounter&) = delete;
    FrameAllocationCounter& operator= (const FrameAllocationCounter&) = delete;
};
} // namespace glitter::render
