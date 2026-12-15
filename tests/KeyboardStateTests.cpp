#include "core/KeyboardState.h"
#include "core/NoteEventQueue.h"

namespace glitter
{
class KeyboardStateTests final : public juce::UnitTest
{
public:
    KeyboardStateTests() : juce::UnitTest ("KeyboardState", "Glitter") {}

    void runTest() override
    {
        beginTest ("note on / off");
        {
            KeyboardState kb;
            kb.apply (NoteEvent::noteOn (60, 0.75f, 1.0));

            const auto& k = kb.getKey (60);
            expect (k.down && ! k.sustained && k.isSounding());
            expectEquals (k.velocity, 0.75f);
            expectEquals (k.pressTime, 1.0);
            expectEquals ((int) k.pressCount, 1);
            expectEquals (kb.getNumSounding(), 1);

            kb.apply (NoteEvent::noteOff (60, 2.0));
            expect (! k.down && ! k.sustained && ! k.isSounding());
            expectEquals (k.releaseTime, 2.0);
            expectEquals (k.endTime, 2.0);
            expectEquals (k.velocity, 0.75f, "velocity is kept after release for fades");
            expectEquals (kb.getNumSounding(), 0);
        }

        beginTest ("NoteOn with velocity 0 is a NoteOff");
        {
            KeyboardState kb;
            kb.apply (NoteEvent::noteOn (40, 1.0f, 1.0));
            kb.apply (NoteEvent::noteOn (40, 0.0f, 1.5));
            expect (! kb.getKey (40).isSounding());
            expectEquals (kb.getKey (40).releaseTime, 1.5);
            expectEquals ((int) kb.getKey (40).pressCount, 1);
        }

        beginTest ("stray NoteOff is ignored");
        {
            KeyboardState kb;
            kb.apply (NoteEvent::noteOff (50, 3.0));
            expect (! kb.getKey (50).isSounding());
            expectEquals (kb.getKey (50).releaseTime, 0.0);
        }

        beginTest ("sustain keeps released keys sounding until pedal up");
        {
            KeyboardState kb;
            kb.apply (NoteEvent::sustain (true, 0.5));
            expect (kb.isPedalDown());

            kb.apply (NoteEvent::noteOn (60, 0.5f, 1.0));
            kb.apply (NoteEvent::noteOn (64, 0.5f, 1.0));
            kb.apply (NoteEvent::noteOff (60, 2.0));

            expect (! kb.getKey (60).down && kb.getKey (60).sustained, "released under pedal -> sustained");
            expect (kb.getKey (64).down && ! kb.getKey (64).sustained, "still held -> down, not sustained");
            expectEquals (kb.getKey (60).releaseTime, 2.0);
            expectEquals (kb.getNumSounding(), 2);

            kb.apply (NoteEvent::sustain (false, 3.0));
            expect (! kb.isPedalDown());
            expect (! kb.getKey (60).isSounding(), "pedal up ends sustained notes");
            expectEquals (kb.getKey (60).endTime, 3.0);
            expect (kb.getKey (64).down, "pedal up does not affect held keys");

            kb.apply (NoteEvent::noteOff (64, 4.0));
            expect (! kb.getKey (64).isSounding(), "pedal is up, so release ends the note");
            expectEquals (kb.getKey (64).endTime, 4.0);
        }

        beginTest ("pedal position threshold");
        {
            KeyboardState kb;
            kb.apply ({ NoteEvent::Type::Sustain, 0, 0.3f, 1.0 });
            expect (! kb.isPedalDown());
            kb.apply ({ NoteEvent::Type::Sustain, 0, 0.6f, 2.0 });
            expect (kb.isPedalDown());
            expectEquals (kb.getPedalChangeTime(), 2.0);
        }

        beginTest ("re-strike while sustained");
        {
            KeyboardState kb;
            kb.apply (NoteEvent::sustain (true, 0.0));
            kb.apply (NoteEvent::noteOn (70, 0.4f, 1.0));
            kb.apply (NoteEvent::noteOff (70, 1.5));
            expect (kb.getKey (70).sustained);

            kb.apply (NoteEvent::noteOn (70, 0.9f, 2.0));
            expect (kb.getKey (70).down && ! kb.getKey (70).sustained);
            expectEquals (kb.getKey (70).velocity, 0.9f);
            expectEquals ((int) kb.getKey (70).pressCount, 2);
        }

        beginTest ("drain applies everything in the queue");
        {
            NoteEventQueue q (16);
            q.push (NoteEvent::noteOn (21, 0.2f, 1.0));
            q.push (NoteEvent::noteOn (108, 1.0f, 1.1));
            q.push (NoteEvent::noteOff (21, 1.2));

            KeyboardState kb;
            expectEquals (kb.drain (q), 3);
            expect (! kb.getKey (21).isSounding());
            expect (kb.getKey (108).down);
            expectEquals (kb.getLastEventTime(), 1.2);
            expectEquals (q.getNumReady(), 0);
            expectEquals (kb.drain (q), 0);
        }

        beginTest ("releaseAll clears keys and pedal");
        {
            KeyboardState kb;
            kb.apply (NoteEvent::sustain (true, 0.0));
            kb.apply (NoteEvent::noteOn (30, 1.0f, 0.0));
            kb.apply (NoteEvent::noteOn (31, 1.0f, 0.0));
            kb.apply (NoteEvent::noteOff (31, 0.5));
            kb.releaseAll (1.0);
            expectEquals (kb.getNumSounding(), 0);
            expect (! kb.isPedalDown());
            expectEquals (kb.getKey (30).endTime, 1.0);
            expectEquals (kb.getKey (31).endTime, 1.0);
        }
    }
};

static KeyboardStateTests keyboardStateTests;
} // namespace glitter
