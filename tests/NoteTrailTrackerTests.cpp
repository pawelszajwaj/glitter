#include "render/NoteTrailTracker.h"

namespace glitter::render
{
class NoteTrailTrackerTests final : public juce::UnitTest
{
public:
    NoteTrailTrackerTests() : juce::UnitTest ("NoteTrailTracker", "Glitter") {}

    void runTest() override
    {
        beginTest ("held then released");
        {
            KeyboardState kb;
            auto trOwner = std::make_unique<NoteTrailTracker>();  // ~100 KB: keep it off the stack
            auto& tr = *trOwner;

            kb.apply (NoteEvent::noteOn (60, 0.8f, 1.0));
            tr.update (kb, 21, 108);
            expectEquals (tr.size(), 1);
            expect (! tr[0].released && ! tr[0].ended);
            expectEquals (tr[0].start, 1.0);
            expectEquals (tr[0].velocity, 0.8f);
            expectEquals (tr[0].note, 60);

            tr.update (kb, 21, 108);
            expectEquals (tr.size(), 1, "no new trail without a new strike");

            kb.apply (NoteEvent::noteOff (60, 2.0));
            tr.update (kb, 21, 108);
            expect (tr[0].released && tr[0].ended);
            expectEquals (tr[0].release, 2.0);
            expectEquals (tr[0].end, 2.0);
        }

        beginTest ("pedal keeps the trail sounding after release");
        {
            KeyboardState kb;
            auto trOwner = std::make_unique<NoteTrailTracker>();  // ~100 KB: keep it off the stack
            auto& tr = *trOwner;

            kb.apply (NoteEvent::sustain (true, 0.5));
            kb.apply (NoteEvent::noteOn (40, 0.5f, 1.0));
            kb.apply (NoteEvent::noteOff (40, 2.0));
            tr.update (kb, 21, 108);
            expect (tr[0].released && ! tr[0].ended);
            expectEquals (tr[0].release, 2.0);

            kb.apply (NoteEvent::sustain (false, 3.0));
            tr.update (kb, 21, 108);
            expect (tr[0].ended);
            expectEquals (tr[0].end, 3.0);
        }

        beginTest ("two strikes within one frame make two trails");
        {
            KeyboardState kb;
            auto trOwner = std::make_unique<NoteTrailTracker>();  // ~100 KB: keep it off the stack
            auto& tr = *trOwner;

            kb.apply (NoteEvent::noteOn (70, 0.5f, 1.0));
            tr.update (kb, 21, 108);
            kb.apply (NoteEvent::noteOff (70, 1.2));
            kb.apply (NoteEvent::noteOn (70, 0.9f, 1.3));
            tr.update (kb, 21, 108);

            expectEquals (tr.size(), 2);
            expect (tr[0].ended);
            expectEquals (tr[0].end, 1.3, "the earlier strike ends at the next one");
            expect (! tr[1].ended);
            expectEquals (tr[1].start, 1.3);
            expectEquals (tr[1].velocity, 0.9f);
        }

        beginTest ("re-strike while pedal-sustained ends the old trail");
        {
            KeyboardState kb;
            auto trOwner = std::make_unique<NoteTrailTracker>();  // ~100 KB: keep it off the stack
            auto& tr = *trOwner;

            kb.apply (NoteEvent::sustain (true, 0.0));
            kb.apply (NoteEvent::noteOn (50, 0.5f, 1.0));
            kb.apply (NoteEvent::noteOff (50, 1.5));
            tr.update (kb, 21, 108);
            kb.apply (NoteEvent::noteOn (50, 0.5f, 2.0));
            tr.update (kb, 21, 108);

            expectEquals (tr.size(), 2);
            expect (tr[0].ended);
            expectEquals (tr[0].release, 1.5);
            expectEquals (tr[0].end, 2.0);
            expect (! tr[1].released);
        }

        beginTest ("out-of-range notes ignored; removal; capacity");
        {
            KeyboardState kb;
            auto trOwner = std::make_unique<NoteTrailTracker>();  // ~100 KB: keep it off the stack
            auto& tr = *trOwner;

            kb.apply (NoteEvent::noteOn (10, 0.5f, 1.0));
            tr.update (kb, 21, 108);
            expectEquals (tr.size(), 0);

            kb.apply (NoteEvent::noteOn (60, 0.5f, 1.0));
            kb.apply (NoteEvent::noteOff (60, 2.0));
            kb.apply (NoteEvent::noteOn (62, 0.5f, 1.0));
            tr.update (kb, 21, 108);
            expectEquals (tr.size(), 2);

            tr.removeEndedBefore (5.0);
            expectEquals (tr.size(), 1, "the still-held note stays");
            expectEquals (tr[0].note, 62);

            // The open trail must still be tracked after being moved by removal.
            kb.apply (NoteEvent::noteOff (62, 6.0));
            tr.update (kb, 21, 108);
            expect (tr[0].ended);
            expectEquals (tr[0].end, 6.0);

            double t = 10.0;
            for (int i = 0; i < NoteTrailTracker::capacity + 50; ++i)
            {
                kb.apply (NoteEvent::noteOn (30 + i % 40, 0.5f, t));
                kb.apply (NoteEvent::noteOff (30 + i % 40, t + 0.01));
                tr.update (kb, 21, 108);
                t += 0.02;
            }

            expectEquals (tr.size(), NoteTrailTracker::capacity);
            double oldest = 1.0e9;
            for (const auto& trail : tr)
                oldest = juce::jmin (oldest, trail.start);
            expect (oldest > 10.5, "the oldest trails were recycled");
        }
    }
};

static NoteTrailTrackerTests noteTrailTrackerTests;
} // namespace glitter::render
