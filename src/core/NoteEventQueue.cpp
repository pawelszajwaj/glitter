#include "NoteEventQueue.h"

namespace glitter
{
NoteEventQueue::NoteEventQueue (int capacityIn)
    : capacity (juce::jmax (1, capacityIn)),
      fifo (capacity + 1),
      buffer (static_cast<size_t> (capacity + 1))
{
}

bool NoteEventQueue::push (const NoteEvent& event) noexcept
{
    int start1, size1, start2, size2;
    fifo.prepareToWrite (1, start1, size1, start2, size2);

    if (size1 + size2 < 1)
    {
        numDropped.fetch_add (1, std::memory_order_relaxed);
        return false;
    }

    buffer[static_cast<size_t> (size1 > 0 ? start1 : start2)] = event;
    fifo.finishedWrite (1);
    return true;
}

bool NoteEventQueue::pop (NoteEvent& event) noexcept
{
    int start1, size1, start2, size2;
    fifo.prepareToRead (1, start1, size1, start2, size2);

    if (size1 + size2 < 1)
        return false;

    event = buffer[static_cast<size_t> (size1 > 0 ? start1 : start2)];
    fifo.finishedRead (1);
    return true;
}
} // namespace glitter
