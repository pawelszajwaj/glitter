#pragma once

#include "NoteSource.h"
#include "NoteEvent.h"

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace glitter
{
/** Fake piano playing, so visuals can be built and tested without a piano (`--demo`).

    A background thread loops through phrases — pedalled chord progressions, fast scale runs,
    long sustained notes with a sparse melody, and full-range sweeps from A0 (21) to C8 (108)
    — with varied velocity, and pushes them into a NoteEventQueue exactly like MIDI input
    would. All notes stay inside the 88-key range.

    In Debug builds every pushed event is written with juce::Logger::writeToLog().
*/
class DemoNoteSource final : public NoteSource
{
public:
    static constexpr int lowestNote = 21;   // A0
    static constexpr int highestNote = 108; // C8

    /** `seed` makes the generated playing reproducible (tests); 0 = random. */
    explicit DemoNoteSource (juce::int64 seed = 0);
    ~DemoNoteSource() override;

    juce::String getName() const override { return "Demo"; }
    bool start (NoteEventQueue& queue) override;
    void stop() override;
    bool isRunning() const override;

    /** Number of events pushed since construction. Any thread. */
    int getNumEventsPushed() const noexcept { return numPushed.load (std::memory_order_relaxed); }

private:
    struct Scheduled
    {
        double time;      // absolute, getEventClockSeconds() clock
        NoteEvent event;
    };

    class Worker;
    std::unique_ptr<Worker> worker;

    NoteEventQueue* queue = nullptr;
    juce::Random random;
    std::vector<Scheduled> schedule;   // current phrase, sorted by time
    size_t cursor = 0;
    double phraseEnd = 0.0;
    int phraseIndex = 0;
    std::array<int, 128> holdCount {}; // overlapping notes of the same pitch, see play()
    bool pedalDown = false;
    std::atomic<int> numPushed { 0 };

    void run (Worker&);
    void play (const NoteEvent&);
    void releaseEverything();

    void generatePhrase (double startTime);
    void addNote (double time, double duration, int note, float velocity);
    void addPedal (double time, bool down);
    float vary (float velocity, float amount);

    double phraseChords (double t0);
    double phraseRun (double t0);
    double phraseSustained (double t0);
    double phraseSweep (double t0);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DemoNoteSource)
};
} // namespace glitter
