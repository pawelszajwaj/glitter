#include "core/NoteEventQueue.h"
#include "midi/MidiNoteConverter.h"

#include <vector>

namespace glitter::midi
{
class MidiNoteConverterTests final : public juce::UnitTest
{
public:
    MidiNoteConverterTests() : juce::UnitTest ("MidiNoteConverter", "Glitter") {}

    void runTest() override
    {
        constexpr double now = 100.0;

        beginTest ("note on / off become NoteEvents with velocity and timestamp");
        {
            NoteEventQueue queue (16);
            MidiNoteConverter converter;

            auto on = juce::MidiMessage::noteOn (1, 60, (juce::uint8) 127);
            on.setTimeStamp (99.5);
            expect (converter.handle (on, queue, now));
            expect (converter.isNoteHeld (60));

            auto off = juce::MidiMessage::noteOff (1, 60, (juce::uint8) 64);
            off.setTimeStamp (99.75);
            expect (converter.handle (off, queue, now));
            expect (! converter.isNoteHeld (60));

            const auto events = drain (queue);
            expectEquals ((int) events.size(), 2);
            expect (events[0].isNoteOn());
            expectEquals ((int) events[0].note, 60);
            expectWithinAbsoluteError (events[0].velocity, 1.0f, 1.0e-6f);
            expectWithinAbsoluteError (events[0].timestamp, 99.5, 1.0e-9);
            expect (events[1].type == NoteEvent::Type::NoteOff);
            expectWithinAbsoluteError (events[1].velocity, 64.0f / 127.0f, 1.0e-6f);
            expectWithinAbsoluteError (events[1].timestamp, 99.75, 1.0e-9);
        }

        beginTest ("note on with velocity 0 is a note off; all channels accepted");
        {
            NoteEventQueue queue (16);
            MidiNoteConverter converter;

            converter.handle (juce::MidiMessage::noteOn (10, 21, (juce::uint8) 40), queue, now);
            expect (converter.isNoteHeld (21));
            converter.handle (juce::MidiMessage::noteOn (10, 21, (juce::uint8) 0), queue, now);
            expect (! converter.isNoteHeld (21));

            const auto events = drain (queue);
            expectEquals ((int) events.size(), 2);
            expect (events[1].isNoteOff());
            expect (events[1].type == NoteEvent::Type::NoteOff);
        }

        beginTest ("CC64 becomes Sustain with the pedal position");
        {
            NoteEventQueue queue (16);
            MidiNoteConverter converter;

            converter.handle (juce::MidiMessage::controllerEvent (1, 64, 127), queue, now);
            expect (converter.isPedalDown());
            converter.handle (juce::MidiMessage::controllerEvent (1, 64, 40), queue, now);  // half pedal, up
            expect (! converter.isPedalDown());
            converter.handle (juce::MidiMessage::controllerEvent (1, 64, 64), queue, now);
            expect (converter.isPedalDown());

            const auto events = drain (queue);
            expectEquals ((int) events.size(), 3);
            expect (events[0].isPedalDown());
            expect (events[1].isSustain() && ! events[1].isPedalDown());
            expectWithinAbsoluteError (events[1].velocity, 40.0f / 127.0f, 1.0e-6f);
            expect (events[2].isPedalDown());
        }

        beginTest ("other messages are ignored");
        {
            NoteEventQueue queue (16);
            MidiNoteConverter converter;

            expect (! converter.handle (juce::MidiMessage::controllerEvent (1, 1, 100), queue, now));
            expect (! converter.handle (juce::MidiMessage::pitchWheel (1, 9000), queue, now));
            expect (! converter.handle (juce::MidiMessage::programChange (1, 3), queue, now));
            expect (! converter.handle (juce::MidiMessage::midiClock(), queue, now));
            expectEquals (queue.getNumReady(), 0);
        }

        beginTest ("releaseAll pushes note offs and pedal up, exactly once");
        {
            NoteEventQueue queue (32);
            MidiNoteConverter converter;

            converter.handle (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), queue, now);
            converter.handle (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90), queue, now);
            converter.handle (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 90), queue, now);
            converter.handle (juce::MidiMessage::noteOff (1, 64), queue, now);
            converter.handle (juce::MidiMessage::controllerEvent (1, 64, 127), queue, now);
            drain (queue);

            converter.releaseAll (queue, 200.0);
            auto events = drain (queue);
            expectEquals ((int) events.size(), 3);
            expect (events[0].isNoteOff() && events[0].note == 60);
            expect (events[1].isNoteOff() && events[1].note == 67);
            expect (events[2].isSustain() && ! events[2].isPedalDown());
            expectWithinAbsoluteError (events[2].timestamp, 200.0, 1.0e-9);
            expectEquals (converter.getNumHeld(), 0);

            converter.releaseAll (queue, 201.0);
            expectEquals (queue.getNumReady(), 0);
        }

        beginTest ("all notes off releases everything held");
        {
            NoteEventQueue queue (16);
            MidiNoteConverter converter;

            converter.handle (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 90), queue, now);
            drain (queue);
            expect (converter.handle (juce::MidiMessage::allNotesOff (1), queue, now));
            const auto events = drain (queue);
            expectEquals ((int) events.size(), 1);
            expect (events[0].isNoteOff() && events[0].note == 50);
        }

        beginTest ("timestamps far from now fall back to now");
        {
            expectWithinAbsoluteError (MidiNoteConverter::chooseTimestamp (99.9, now), 99.9, 1.0e-9);
            expectWithinAbsoluteError (MidiNoteConverter::chooseTimestamp (0.0, now), now, 1.0e-9);
            expectWithinAbsoluteError (MidiNoteConverter::chooseTimestamp (5.0, now), now, 1.0e-9);
            expectWithinAbsoluteError (MidiNoteConverter::chooseTimestamp (99999.0, now), now, 1.0e-9);
        }
    }

private:
    static std::vector<NoteEvent> drain (NoteEventQueue& queue)
    {
        std::vector<NoteEvent> events;
        NoteEvent e;

        while (queue.pop (e))
            events.push_back (e);

        return events;
    }
};

static MidiNoteConverterTests midiNoteConverterTests;
} // namespace glitter::midi
