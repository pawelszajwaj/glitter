#pragma once

#include <juce_core/juce_core.h>

#include <cstdint>
#include <type_traits>

namespace glitter
{
/** The clock every NoteEvent timestamp uses: seconds since the same origin as
    juce::Time::getMillisecondCounterHiRes().

    juce::MidiInput stamps incoming juce::MidiMessages on this same clock
    (MidiMessage::getTimeStamp() is in seconds), so MIDI timestamps can be copied straight
    into NoteEvent::timestamp. The renderer reads the same clock to animate.
*/
inline double getEventClockSeconds() noexcept
{
    return juce::Time::getMillisecondCounterHiRes() * 0.001;
}

/** One thing that happened on the keyboard. Plain value type: trivially copyable, no
    allocation, safe to pass through NoteEventQueue.

    - NoteOn:  `note` 0–127, `velocity` 0–1. A NoteOn with velocity 0 means NoteOff
               (MIDI convention); KeyboardState treats it that way.
    - NoteOff: `note` 0–127, `velocity` = release velocity 0–1 (usually 0, may be ignored).
    - Sustain: `note` unused (0), `velocity` = pedal position 0–1; the pedal counts as down
               when position >= 0.5 (MIDI CC64 >= 64).
*/
struct NoteEvent
{
    enum class Type : std::uint8_t
    {
        NoteOn,
        NoteOff,
        Sustain
    };

    Type type = Type::NoteOn;
    std::uint8_t note = 0;    // 0–127, MIDI note number (60 = middle C)
    float velocity = 0.0f;    // 0–1, see above
    double timestamp = 0.0;   // seconds, getEventClockSeconds() clock

    static constexpr float sustainThreshold = 0.5f;

    static NoteEvent noteOn (int noteNumber, float vel, double time) noexcept
    {
        return { Type::NoteOn, toNote (noteNumber), vel, time };
    }

    static NoteEvent noteOff (int noteNumber, double time, float releaseVelocity = 0.0f) noexcept
    {
        return { Type::NoteOff, toNote (noteNumber), releaseVelocity, time };
    }

    static NoteEvent sustain (bool down, double time) noexcept
    {
        return { Type::Sustain, 0, down ? 1.0f : 0.0f, time };
    }

    bool isNoteOn() const noexcept       { return type == Type::NoteOn && velocity > 0.0f; }
    bool isNoteOff() const noexcept      { return type == Type::NoteOff || (type == Type::NoteOn && velocity <= 0.0f); }
    bool isSustain() const noexcept      { return type == Type::Sustain; }
    bool isPedalDown() const noexcept    { return type == Type::Sustain && velocity >= sustainThreshold; }

private:
    static std::uint8_t toNote (int n) noexcept
    {
        jassert (n >= 0 && n <= 127);
        return static_cast<std::uint8_t> (juce::jlimit (0, 127, n));
    }
};

static_assert (std::is_trivially_copyable_v<NoteEvent>);
} // namespace glitter
