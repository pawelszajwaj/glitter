#pragma once

#include "NoteEvent.h"
#include "NoteSink.h"

#include <atomic>
#include <cstdint>
#include <vector>

namespace glitter
{
/** Lock-free single-producer / single-consumer FIFO of NoteEvents (juce::AbstractFifo).

    - Exactly one thread pushes (the active NoteSource: MIDI callback or demo thread) and
      exactly one thread pops (the render thread, via KeyboardState::drain()).
    - Capacity is fixed at construction; push() and pop() never allocate, lock or block, so
      push() is safe to call from a MIDI callback.
    - When the queue is full, push() drops the event and returns false; the number of dropped
      events is counted (getNumDropped()).

    Handing the producer role from one source to another (e.g. demo -> MIDI) is fine as long
    as the old one has fully stopped first (NoteSource::stop() guarantees that).
*/
class NoteEventQueue final : public NoteSink
{
public:
    static constexpr int defaultCapacity = 4096;

    /** Allocates room for exactly `capacity` events. Message thread, before any source starts. */
    explicit NoteEventQueue (int capacity = defaultCapacity);

    /** Producer thread only. Returns false (and counts a drop) if the queue is full. */
    bool push (const NoteEvent& event) noexcept override;

    /** Consumer thread only. Returns false if the queue is empty. */
    bool pop (NoteEvent& event) noexcept;

    /** Number of events waiting. Exact on the consumer thread, a lower/upper bound elsewhere. */
    int getNumReady() const noexcept        { return fifo.getNumReady(); }

    /** Maximum number of events the queue can hold. */
    int getCapacity() const noexcept        { return capacity; }

    /** Total events dropped because the queue was full. Any thread. */
    std::uint32_t getNumDropped() const noexcept { return numDropped.load (std::memory_order_relaxed); }

private:
    const int capacity;
    juce::AbstractFifo fifo;            // sized capacity + 1: AbstractFifo keeps one slot free
    std::vector<NoteEvent> buffer;      // allocated once in the constructor, never resized
    std::atomic<std::uint32_t> numDropped { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteEventQueue)
};
} // namespace glitter
