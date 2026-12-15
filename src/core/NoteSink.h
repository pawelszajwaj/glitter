#pragma once

#include "NoteEvent.h"

#include <array>

namespace glitter
{
/** Somewhere a NoteSource can push NoteEvents to.

    push() is called from the source's own thread (MIDI callback, demo thread), so every
    implementation must be real-time safe: no locks, no allocation, no blocking.
    Returns false if the event was dropped.
*/
class NoteSink
{
public:
    virtual ~NoteSink() = default;
    virtual bool push (const NoteEvent& event) noexcept = 0;
};

/** Forwards each event to several sinks, so one note source can feed both the renderer's
    queue and the audio engine's queue.

    Set up with add() on the message thread *before* the source starts; don't change it
    while a source is running. Fixed capacity, never allocates.
*/
class NoteFanout final : public NoteSink
{
public:
    static constexpr int maxSinks = 4;

    /** Returns false if full. Message thread, source stopped. */
    bool add (NoteSink& sink) noexcept
    {
        if (numSinks >= maxSinks)
            return false;

        sinks[static_cast<size_t> (numSinks++)] = &sink;
        return true;
    }

    /** Removes a sink if present. Message thread, source stopped. */
    void remove (NoteSink& sink) noexcept
    {
        for (int i = 0; i < numSinks; ++i)
        {
            if (sinks[static_cast<size_t> (i)] == &sink)
            {
                sinks[static_cast<size_t> (i)] = sinks[static_cast<size_t> (numSinks - 1)];
                sinks[static_cast<size_t> (--numSinks)] = nullptr;
                return;
            }
        }
    }

    int getNumSinks() const noexcept { return numSinks; }

    /** Pushes to every sink. Returns false if any of them dropped the event. */
    bool push (const NoteEvent& event) noexcept override
    {
        bool allAccepted = true;

        for (int i = 0; i < numSinks; ++i)
            allAccepted = sinks[static_cast<size_t> (i)]->push (event) && allAccepted;

        return allAccepted;
    }

private:
    std::array<NoteSink*, maxSinks> sinks {};
    int numSinks = 0;
};
} // namespace glitter
