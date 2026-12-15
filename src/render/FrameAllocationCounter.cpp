#include "FrameAllocationCounter.h"

#include <atomic>

#if defined (_MSC_VER) && defined (_DEBUG)
 #include <crtdbg.h>
 #define GLITTER_COUNT_ALLOCATIONS 1
#else
 #define GLITTER_COUNT_ALLOCATIONS 0
#endif

namespace glitter::render
{
#if GLITTER_COUNT_ALLOCATIONS
namespace
{
std::atomic<std::uint64_t> allocationCount { 0 };
std::atomic<int> numCounters { 0 };
thread_local bool countingThisThread = false;
_CRT_ALLOC_HOOK previousHook = nullptr;

int __cdecl allocHook (int allocType, void* userData, size_t size, int blockType,
                       long requestNumber, const unsigned char* fileName, int lineNumber)
{
    if (countingThisThread && (allocType == _HOOK_ALLOC || allocType == _HOOK_REALLOC))
        allocationCount.fetch_add (1, std::memory_order_relaxed);

    return previousHook != nullptr
               ? previousHook (allocType, userData, size, blockType, requestNumber, fileName, lineNumber)
               : 1;
}
} // namespace

FrameAllocationCounter::FrameAllocationCounter()
{
    if (numCounters.fetch_add (1) == 0)
        previousHook = _CrtSetAllocHook (allocHook);
}

FrameAllocationCounter::~FrameAllocationCounter()
{
    if (numCounters.fetch_sub (1) == 1)
        _CrtSetAllocHook (previousHook);
}

bool FrameAllocationCounter::isAvailable() noexcept       { return true; }
void FrameAllocationCounter::beginFrame() noexcept         { countingThisThread = true; }
void FrameAllocationCounter::endFrame() noexcept           { countingThisThread = false; }
std::uint64_t FrameAllocationCounter::takeCount() noexcept { return allocationCount.exchange (0); }

#else

FrameAllocationCounter::FrameAllocationCounter() = default;
FrameAllocationCounter::~FrameAllocationCounter() = default;
bool FrameAllocationCounter::isAvailable() noexcept       { return false; }
void FrameAllocationCounter::beginFrame() noexcept         {}
void FrameAllocationCounter::endFrame() noexcept           {}
std::uint64_t FrameAllocationCounter::takeCount() noexcept { return 0; }

#endif
} // namespace glitter::render
