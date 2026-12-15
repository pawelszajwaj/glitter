#include "MidiNoteConverter.h"

#include <cmath>

namespace glitter::midi
{
bool MidiNoteConverter::handle (const juce::MidiMessage& message, NoteSink& sink, double now) noexcept
{
    const auto time = chooseTimestamp (message.getTimeStamp(), now);

    if (message.isNoteOn (false)) // velocity > 0
    {
        const auto note = message.getNoteNumber();
        held[(size_t) note] = true;
        sink.push (NoteEvent::noteOn (note, message.getFloatVelocity(), time));
        return true;
    }

    if (message.isNoteOff (true)) // includes note on with velocity 0
    {
        const auto note = message.getNoteNumber();
        held[(size_t) note] = false;
        sink.push (NoteEvent::noteOff (note, time, message.getFloatVelocity()));
        return true;
    }

    if (message.isSustainPedalOn() || message.isSustainPedalOff())
    {
        const auto position = (float) message.getControllerValue() / 127.0f;
        pedalDown = position >= NoteEvent::sustainThreshold;
        sink.push ({ NoteEvent::Type::Sustain, 0, position, time });
        return true;
    }

    if (message.isAllNotesOff() || message.isAllSoundOff())
    {
        const auto hadSomething = pedalDown || getNumHeld() > 0;
        releaseAll (sink, time);
        return hadSomething;
    }

    return false;
}

void MidiNoteConverter::releaseAll (NoteSink& sink, double time) noexcept
{
    for (int note = 0; note < (int) held.size(); ++note)
    {
        if (held[(size_t) note])
        {
            held[(size_t) note] = false;
            sink.push (NoteEvent::noteOff (note, time));
        }
    }

    if (pedalDown)
    {
        pedalDown = false;
        sink.push (NoteEvent::sustain (false, time));
    }
}

void MidiNoteConverter::reset() noexcept
{
    held.fill (false);
    pedalDown = false;
}

bool MidiNoteConverter::isNoteHeld (int note) const noexcept
{
    return note >= 0 && note < (int) held.size() && held[(size_t) note];
}

int MidiNoteConverter::getNumHeld() const noexcept
{
    int count = 0;

    for (auto h : held)
        count += h ? 1 : 0;

    return count;
}

double MidiNoteConverter::chooseTimestamp (double messageTime, double now) noexcept
{
    return (messageTime > 0.0 && std::abs (messageTime - now) <= maxTimestampSkew) ? messageTime : now;
}
} // namespace glitter::midi
