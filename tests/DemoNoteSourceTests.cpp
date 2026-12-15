#include "core/DemoNoteSource.h"
#include "core/KeyboardState.h"
#include "core/NoteEventQueue.h"

namespace glitter
{
class DemoNoteSourceTests final : public juce::UnitTest
{
public:
    DemoNoteSourceTests() : juce::UnitTest ("DemoNoteSource", "Glitter") {}

    void runTest() override
    {
        beginTest ("plays valid events into the queue and leaves nothing held after stop");
        {
            NoteEventQueue queue;
            DemoNoteSource demo (1234);

            expect (demo.start (queue));
            expect (demo.isRunning());
            juce::Thread::sleep (1500);
            demo.stop();
            expect (! demo.isRunning());

            expectGreaterThan (demo.getNumEventsPushed(), 10);
            expectEquals (queue.getNumReady(), demo.getNumEventsPushed());
            expectEquals ((int) queue.getNumDropped(), 0);

            KeyboardState keyboard;
            NoteEvent e;
            bool valid = true;
            double lastTime = 0.0;
            int noteOns = 0;

            while (queue.pop (e))
            {
                if (! e.isSustain())
                    valid = valid && e.note >= DemoNoteSource::lowestNote && e.note <= DemoNoteSource::highestNote;

                if (e.isNoteOn())
                {
                    valid = valid && e.velocity > 0.0f && e.velocity <= 1.0f;
                    ++noteOns;
                }

                valid = valid && e.timestamp >= lastTime;
                lastTime = e.timestamp;
                keyboard.apply (e);
            }

            expect (valid, "notes in 21..108, velocity in (0, 1], timestamps ascending");
            expectGreaterThan (noteOns, 4);
            expectEquals (keyboard.getNumSounding(), 0, "stop() released every note");
            expect (! keyboard.isPedalDown(), "stop() lifted the pedal");
        }

        beginTest ("stop is safe when not running, restart works");
        {
            NoteEventQueue queue;
            DemoNoteSource demo (99);
            demo.stop();
            expect (demo.start (queue));
            demo.stop();
            expect (demo.start (queue));
            demo.stop();
            expect (! demo.isRunning());
        }
    }
};

static DemoNoteSourceTests demoNoteSourceTests;
} // namespace glitter
