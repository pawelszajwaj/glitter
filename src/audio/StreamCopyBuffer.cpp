#include "StreamCopyBuffer.h"

namespace glitter::audio
{
void StreamCopyBuffer::allocate (int minCapacityFrames)
{
    uint32_t size = 1;

    while (size < static_cast<uint32_t> (juce::jmax (2, minCapacityFrames)))
        size <<= 1;

    storage.setSize (numChannels, static_cast<int> (size));
    storage.clear();
    capacity = size;
    mask = size - 1;
    writePos.store (0, std::memory_order_relaxed);
    readPos.store (0, std::memory_order_relaxed);
    droppedFrames.store (0, std::memory_order_relaxed);
}

bool StreamCopyBuffer::reserve (int numFrames, uint32_t& start) noexcept
{
    if (numFrames <= 0 || capacity == 0)
        return false;

    start = writePos.load (std::memory_order_relaxed);
    const auto r = readPos.load (std::memory_order_acquire);
    const auto used = start - r;

    if (static_cast<uint32_t> (numFrames) > capacity - used)
    {
        droppedFrames.fetch_add (static_cast<uint32_t> (numFrames), std::memory_order_relaxed);
        return false;
    }

    return true;
}

bool StreamCopyBuffer::write (const float* left, const float* right, int numFrames) noexcept
{
    uint32_t start = 0;

    if (left == nullptr || ! reserve (numFrames, start))
        return false;

    if (right == nullptr)
        right = left;

    const auto first = static_cast<int> (start & mask);
    const auto firstPart = juce::jmin (numFrames, static_cast<int> (capacity) - first);
    const auto secondPart = numFrames - firstPart;

    storage.copyFrom (0, first, left, firstPart);
    storage.copyFrom (1, first, right, firstPart);

    if (secondPart > 0)
    {
        storage.copyFrom (0, 0, left + firstPart, secondPart);
        storage.copyFrom (1, 0, right + firstPart, secondPart);
    }

    writePos.store (start + static_cast<uint32_t> (numFrames), std::memory_order_release);
    return true;
}

bool StreamCopyBuffer::writeSilence (int numFrames) noexcept
{
    uint32_t start = 0;

    if (! reserve (numFrames, start))
        return false;

    const auto first = static_cast<int> (start & mask);
    const auto firstPart = juce::jmin (numFrames, static_cast<int> (capacity) - first);
    const auto secondPart = numFrames - firstPart;

    storage.clear (first, firstPart);

    if (secondPart > 0)
        storage.clear (0, secondPart);

    writePos.store (start + static_cast<uint32_t> (numFrames), std::memory_order_release);
    return true;
}
} // namespace glitter::audio
