#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "core/NoteSink.h"

#include <array>

namespace glitter::midi
{
/** Turns raw MIDI messages into NoteEvents and remembers what is held, so everything can be
    released if the device goes away.

    - Note on (velocity > 0)      -> NoteEvent::NoteOn, velocity / 127
    - Note off / note on vel 0    -> NoteEvent::NoteOff (release velocity kept)
    - CC64 (sustain)              -> NoteEvent::Sustain, position = value / 127 (half-pedal
                                     values are passed through; down means >= 64)
    - CC120 / CC123 (all sound / all notes off) -> releaseAll()
    Every MIDI channel is accepted. Everything else is ignored.

    Real-time safe: no locks, no allocation, no logging. Not thread-safe: only the current
    producer (the MIDI callback while the device is open, the message thread after it has
    been closed) may call it.
*/
class MidiNoteConverter
{
public:
    /** Converts one message and pushes the result into `sink`. `now` is
        getEventClockSeconds() at arrival; see chooseTimestamp(). Returns true if something
        was pushed. */
    bool handle (const juce::MidiMessage& message, NoteSink& sink, double now) noexcept;

    /** Pushes a NoteOff for every held note and pedal-up if the pedal is down, then forgets
        them. */
    void releaseAll (NoteSink& sink, double time) noexcept;

    /** Forgets everything without pushing. */
    void reset() noexcept;

    bool isNoteHeld (int note) const noexcept;
    bool isPedalDown() const noexcept            { return pedalDown; }
    int getNumHeld() const noexcept;

    /** JUCE MIDI timestamps already use the getEventClockSeconds() clock; this guards against
        a backend that stamps differently (0 or a far-off time) by falling back to `now`. */
    static double chooseTimestamp (double messageTime, double now) noexcept;

    static constexpr double maxTimestampSkew = 1.0; // seconds

private:
    std::array<bool, 128> held {};
    bool pedalDown = false;
};
} // namespace glitter::midi
