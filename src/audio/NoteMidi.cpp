#include "NoteMidi.h"

namespace glitter::audio
{
juce::MidiMessage toMidiMessage (const NoteEvent& event, int channel) noexcept
{
    const int note = juce::jlimit (0, 127, static_cast<int> (event.note));

    if (event.isSustain())
    {
        const auto value = juce::jlimit (0, 127, juce::roundToInt (event.velocity * 127.0f));
        return juce::MidiMessage::controllerEvent (channel, 64, value);
    }

    if (event.isNoteOff())
    {
        const auto release = static_cast<juce::uint8> (juce::jlimit (0, 127, juce::roundToInt (event.velocity * 127.0f)));
        return juce::MidiMessage::noteOff (channel, note, release);
    }

    // A real NoteOn: never send velocity 0 (that would be a note off).
    const auto velocity = static_cast<juce::uint8> (juce::jlimit (1, 127, juce::roundToInt (event.velocity * 127.0f)));
    return juce::MidiMessage::noteOn (channel, note, velocity);
}
} // namespace glitter::audio
