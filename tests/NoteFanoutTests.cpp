#include "core/NoteEventQueue.h"
#include "core/NoteSink.h"

namespace glitter
{
class NoteFanoutTests final : public juce::UnitTest
{
public:
    NoteFanoutTests() : juce::UnitTest ("NoteFanout", "Glitter") {}

    void runTest() override
    {
        beginTest ("forwards every event to every sink");
        {
            NoteEventQueue a (8), b (8);
            NoteFanout fanout;
            expect (fanout.add (a));
            expect (fanout.add (b));

            expect (fanout.push (NoteEvent::noteOn (60, 0.5f, 1.0)));
            expect (fanout.push (NoteEvent::noteOff (60, 2.0)));

            expectEquals (a.getNumReady(), 2);
            expectEquals (b.getNumReady(), 2);
        }

        beginTest ("reports a drop if any sink is full, others still receive");
        {
            NoteEventQueue small (1), big (8);
            NoteFanout fanout;
            fanout.add (small);
            fanout.add (big);

            expect (fanout.push (NoteEvent::noteOn (60, 0.5f, 1.0)));
            expect (! fanout.push (NoteEvent::noteOn (61, 0.5f, 1.1)));
            expectEquals (big.getNumReady(), 2);
            expectEquals ((int) small.getNumDropped(), 1);
        }

        beginTest ("add respects capacity, remove works");
        {
            NoteEventQueue q[NoteFanout::maxSinks + 1];
            NoteFanout fanout;

            for (int i = 0; i < NoteFanout::maxSinks; ++i)
                expect (fanout.add (q[i]));

            expect (! fanout.add (q[NoteFanout::maxSinks]));

            fanout.remove (q[0]);
            expectEquals (fanout.getNumSinks(), NoteFanout::maxSinks - 1);
            fanout.push (NoteEvent::noteOn (60, 0.5f, 1.0));
            expectEquals (q[0].getNumReady(), 0);
            expectEquals (q[1].getNumReady(), 1);
        }
    }
};

static NoteFanoutTests noteFanoutTests;
} // namespace glitter
