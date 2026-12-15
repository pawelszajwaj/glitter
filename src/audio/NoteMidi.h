#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "core/NoteEvent.h"

namespace glitter::audio
{
/** NoteEvent -> MIDI message for the hosted plugin. Real-time safe (no allocation).

    NoteOn -> note on (velocity 0–1 scaled to 1–127; a zero-velocity NoteOn becomes a note off)
    NoteOff -> note off with the release velocity
    Sustain -> CC64 with the pedal position scaled to 0–127 (continuous, so half-pedalling
               reaches the plugin)
*/
juce::MidiMessage toMidiMessage (const NoteEvent& event, int channel = 1) noexcept;
} // namespace glitter::audio
