#pragma once

#include <juce_core/juce_core.h>

#include "NoteSink.h"

namespace glitter
{
/** Anything that produces NoteEvents: the MIDI input (Lane C), DemoNoteSource, ...

    Contract:
    - start() and stop() are called from the message thread.
    - Between start() and stop() the source pushes into its sink from its own thread (MIDI
      callback, worker thread). The sink is usually a NoteFanout feeding the renderer's
      NoteEventQueue and the audio engine's NoteEventQueue; each of those queues has this
      source as its single producer. Only one source may be started at a time.
    - When stop() returns, the source no longer touches the sink. Where it can, it pushes
      NoteOffs / pedal-up for anything it left held, so no key stays stuck.
    - stop() is safe to call when not running; destructors call stop().
*/
class NoteSource
{
public:
    virtual ~NoteSource() = default;

    /** Human-readable name, e.g. "Demo" or the MIDI device name. */
    virtual juce::String getName() const = 0;

    /** Starts pushing events into `sink`. Returns false if the source could not start
        (e.g. the MIDI device is gone). The sink must outlive the running source. */
    virtual bool start (NoteSink& sink) = 0;

    /** Stops producing. Blocks until the source has finished touching the sink. */
    virtual void stop() = 0;

    virtual bool isRunning() const = 0;
};
} // namespace glitter
