#pragma once

#include <juce_core/juce_core.h>

namespace glitter
{
class NoteEventQueue;

/** Anything that produces NoteEvents: the MIDI input (Lane C), DemoNoteSource, ...

    Contract:
    - start() and stop() are called from the message thread.
    - Between start() and stop() the source is the queue's single producer: it pushes from
      its own thread (MIDI callback, worker thread) with NoteEventQueue::push(), which never
      blocks or allocates. Only one source may be started on a given queue at a time.
    - When stop() returns, the source no longer touches the queue. Where it can, it pushes
      NoteOffs / pedal-up for anything it left held, so no key stays stuck.
    - stop() is safe to call when not running; destructors call stop().
*/
class NoteSource
{
public:
    virtual ~NoteSource() = default;

    /** Human-readable name, e.g. "Demo" or the MIDI device name. */
    virtual juce::String getName() const = 0;

    /** Starts pushing events into `queue`. Returns false if the source could not start
        (e.g. the MIDI device is gone). The queue must outlive the running source. */
    virtual bool start (NoteEventQueue& queue) = 0;

    /** Stops producing. Blocks until the source has finished touching the queue. */
    virtual void stop() = 0;

    virtual bool isRunning() const = 0;
};
} // namespace glitter
