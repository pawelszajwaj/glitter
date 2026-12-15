#include "core/NoteEventQueue.h"

#include <thread>

namespace glitter
{
class NoteEventQueueTests final : public juce::UnitTest
{
public:
    NoteEventQueueTests() : juce::UnitTest ("NoteEventQueue", "Glitter") {}

    void runTest() override
    {
        beginTest ("push/pop keeps order and contents");
        {
            NoteEventQueue q (8);
            expect (q.push (NoteEvent::noteOn (60, 0.5f, 1.0)));
            expect (q.push (NoteEvent::noteOff (60, 2.0)));
            expect (q.push (NoteEvent::sustain (true, 3.0)));
            expectEquals (q.getNumReady(), 3);

            NoteEvent e;
            expect (q.pop (e));
            expect (e.type == NoteEvent::Type::NoteOn && e.note == 60 && e.velocity == 0.5f && e.timestamp == 1.0);
            expect (q.pop (e));
            expect (e.type == NoteEvent::Type::NoteOff && e.note == 60 && e.timestamp == 2.0);
            expect (q.pop (e));
            expect (e.isPedalDown() && e.timestamp == 3.0);
            expect (! q.pop (e), "empty queue pops nothing");
        }

        beginTest ("holds exactly its capacity, then drops and counts");
        {
            NoteEventQueue q (4);
            expectEquals (q.getCapacity(), 4);

            for (int i = 0; i < 4; ++i)
                expect (q.push (NoteEvent::noteOn (40 + i, 1.0f, i)), "push within capacity");

            expect (! q.push (NoteEvent::noteOn (99, 1.0f, 9.0)), "push when full fails");
            expect (! q.push (NoteEvent::noteOn (99, 1.0f, 9.0)));
            expectEquals ((int) q.getNumDropped(), 2);

            NoteEvent e;
            for (int i = 0; i < 4; ++i)
            {
                expect (q.pop (e));
                expectEquals ((int) e.note, 40 + i, "overflow did not overwrite older events");
            }
            expect (! q.pop (e));

            expect (q.push (NoteEvent::noteOn (50, 1.0f, 0.0)), "usable again after draining");
        }

        beginTest ("wraps around many times");
        {
            NoteEventQueue q (5);
            NoteEvent e;
            int next = 0;
            bool ok = true;

            for (int round = 0; round < 1000; ++round)
            {
                const int n = 1 + round % 5;
                for (int i = 0; i < n; ++i)
                    ok = ok && q.push (NoteEvent::noteOn ((round * 7 + i) % 128, 1.0f, (double) (next + i)));

                for (int i = 0; i < n; ++i)
                {
                    ok = ok && q.pop (e);
                    ok = ok && e.timestamp == (double) next++;
                }
            }

            expect (ok);
            expect (! q.pop (e));
        }

        beginTest ("one producer thread, one consumer thread");
        {
            NoteEventQueue q (64);
            constexpr int total = 200000;

            std::thread producer ([&q]
            {
                for (int i = 0; i < total; ++i)
                    while (! q.push (NoteEvent::noteOn (i % 128, 1.0f, (double) i)))
                        std::this_thread::yield();
            });

            NoteEvent e;
            int received = 0;
            bool inOrder = true;

            while (received < total)
            {
                if (q.pop (e))
                {
                    inOrder = inOrder && e.timestamp == (double) received && e.note == received % 128;
                    ++received;
                }
                else
                {
                    std::this_thread::yield();
                }
            }

            producer.join();
            expect (inOrder, "events arrive complete and in order");
            expectEquals (received, total);
        }
    }
};

static NoteEventQueueTests noteEventQueueTests;
} // namespace glitter
