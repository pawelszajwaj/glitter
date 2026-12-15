#include "DemoNoteSource.h"

#include "NoteEventQueue.h"

#include <algorithm>

namespace glitter
{
//==============================================================================
class DemoNoteSource::Worker final : public juce::Thread
{
public:
    explicit Worker (DemoNoteSource& o) : juce::Thread ("Glitter demo notes"), owner (o) {}
    void run() override { owner.run (*this); }

private:
    DemoNoteSource& owner;
};

namespace
{
#if JUCE_DEBUG
juce::String describe (const NoteEvent& e)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    juce::String s ("[demo] ");

    switch (e.type)
    {
        case NoteEvent::Type::NoteOn:  s << "NoteOn  "; break;
        case NoteEvent::Type::NoteOff: s << "NoteOff "; break;
        case NoteEvent::Type::Sustain: s << "Sustain " << (e.isPedalDown() ? "down" : "up  "); break;
    }

    if (e.type != NoteEvent::Type::Sustain)
        s << juce::String (e.note).paddedLeft (' ', 3) << ' '
          << (juce::String (names[e.note % 12]) + juce::String (e.note / 12 - 1)).paddedRight (' ', 4)
          << " vel " << juce::String (e.velocity, 2);

    s << "  t=" << juce::String (e.timestamp, 3);
    return s;
}
#endif

int sortPriority (const NoteEvent& e)
{
    // At equal times: release first, then pedal changes, then new notes. That makes
    // "pedal up, strike next chord" and "release, re-strike same note" come out right.
    if (e.isNoteOff()) return 0;
    if (e.isSustain()) return 1;
    return 2;
}
} // namespace

//==============================================================================
DemoNoteSource::DemoNoteSource (juce::int64 seed)
    : random (seed != 0 ? seed : juce::Time::currentTimeMillis())
{
    schedule.reserve (512);
}

DemoNoteSource::~DemoNoteSource()
{
    stop();
}

bool DemoNoteSource::start (NoteEventQueue& q)
{
    stop();

    queue = &q;
    schedule.clear();
    cursor = 0;
    phraseIndex = 0;
    phraseEnd = getEventClockSeconds() + 0.3;
    holdCount.fill (0);
    pedalDown = false;

    worker = std::make_unique<Worker> (*this);
    return worker->startThread();
}

void DemoNoteSource::stop()
{
    if (worker == nullptr)
        return;

    worker->signalThreadShouldExit();
    worker->notify();
    worker->stopThread (2000);
    worker = nullptr;
    queue = nullptr;
}

bool DemoNoteSource::isRunning() const
{
    return worker != nullptr && worker->isThreadRunning();
}

//==============================================================================
void DemoNoteSource::run (Worker& thread)
{
    while (! thread.threadShouldExit())
    {
        if (cursor >= schedule.size())
        {
            generatePhrase (juce::jmax (phraseEnd, getEventClockSeconds()));
            continue;
        }

        const auto& next = schedule[cursor];
        const auto waitMs = static_cast<int> ((next.time - getEventClockSeconds()) * 1000.0);

        if (waitMs >= 1)
        {
            thread.wait (juce::jmin (waitMs, 50));
            continue;
        }

        play (next.event);
        ++cursor;
    }

    releaseEverything();
}

void DemoNoteSource::play (const NoteEvent& scheduled)
{
    auto e = scheduled;
    e.timestamp = getEventClockSeconds(); // stamped on "arrival", like MIDI input

    // Phrases may overlap the same pitch (e.g. a chord note also in the bass line).
    // Count holds per pitch so a NoteOff only goes out when the last hold ends.
    if (e.isNoteOn())
    {
        ++holdCount[e.note];
    }
    else if (e.isNoteOff())
    {
        if (holdCount[e.note] == 0 || --holdCount[e.note] > 0)
            return;
    }
    else
    {
        if (e.isPedalDown() == pedalDown)
            return;

        pedalDown = e.isPedalDown();
    }

    if (queue->push (e))
        numPushed.fetch_add (1, std::memory_order_relaxed);

   #if JUCE_DEBUG
    juce::Logger::writeToLog (describe (e));
   #endif
}

void DemoNoteSource::releaseEverything()
{
    const auto now = getEventClockSeconds();

    for (int n = 0; n < 128; ++n)
    {
        if (holdCount[(size_t) n] > 0)
        {
            holdCount[(size_t) n] = 1;
            play (NoteEvent::noteOff (n, now));
        }
    }

    if (pedalDown)
        play (NoteEvent::sustain (false, now));
}

//==============================================================================
void DemoNoteSource::addNote (double time, double duration, int note, float velocity)
{
    if (note < lowestNote || note > highestNote)
        return;

    schedule.push_back ({ time, NoteEvent::noteOn (note, juce::jlimit (0.05f, 1.0f, velocity), time) });
    schedule.push_back ({ time + duration, NoteEvent::noteOff (note, time + duration) });
}

void DemoNoteSource::addPedal (double time, bool down)
{
    schedule.push_back ({ time, NoteEvent::sustain (down, time) });
}

float DemoNoteSource::vary (float velocity, float amount)
{
    return velocity + (random.nextFloat() * 2.0f - 1.0f) * amount;
}

void DemoNoteSource::generatePhrase (double startTime)
{
    schedule.clear();
    cursor = 0;

    switch (phraseIndex++ % 4)
    {
        case 0:  phraseEnd = phraseChords (startTime);    break;
        case 1:  phraseEnd = phraseRun (startTime);       break;
        case 2:  phraseEnd = phraseSweep (startTime);     break;
        default: phraseEnd = phraseSustained (startTime); break;
    }

    std::stable_sort (schedule.begin(), schedule.end(), [] (const Scheduled& a, const Scheduled& b)
    {
        if (a.time != b.time)
            return a.time < b.time;

        return sortPriority (a.event) < sortPriority (b.event);
    });
}

// Four pedalled chords (left-hand octave bass, right-hand voicing), sometimes rolled.
double DemoNoteSource::phraseChords (double t0)
{
    static constexpr int progressions[2][4] = { { 0, 9, 5, 7 }, { 0, 5, 9, 7 } };
    const auto& progression = progressions[random.nextInt (2)];

    const int base = 48 + random.nextInt (8);                // C3..G3
    const double chordLength = 1.2 + random.nextDouble() * 0.5;
    const float loudness = 0.45f + random.nextFloat() * 0.4f;

    for (int i = 0; i < 4; ++i)
    {
        const double t = t0 + i * chordLength;

        if (i > 0)
            addPedal (t, false);

        addPedal (t + 0.07, true);                           // legato pedalling

        const int root = base + progression[i];
        const int third = progression[i] == 9 ? 3 : 4;       // vi is minor

        addNote (t, chordLength * 0.45, root - 12, vary (loudness + 0.1f, 0.08f));
        addNote (t, chordLength * 0.45, root - 24, vary (loudness, 0.08f));

        const double roll = random.nextBool() ? 0.022 : 0.0;
        const int voicing[] = { root + 12, root + 12 + third, root + 19, root + 24 };

        for (int v = 0; v < 4; ++v)
            addNote (t + v * roll, chordLength * 0.55, voicing[v], vary (loudness, 0.12f));
    }

    const double end = t0 + 4 * chordLength;
    addPedal (end + 0.4, false);
    return end + 0.6;
}

// Fast major-scale run up and back down with a crescendo/decrescendo over a held bass.
double DemoNoteSource::phraseRun (double t0)
{
    static constexpr int scale[] = { 0, 2, 4, 5, 7, 9, 11 };

    const int start = 45 + random.nextInt (12);
    const int octaves = 2 + random.nextInt (2);
    const double step = 0.05 + random.nextDouble() * 0.025;

    const int stepsUp = 7 * octaves;
    const int total = stepsUp * 2 + 1;

    for (int k = 0; k < total; ++k)
    {
        const int degree = k <= stepsUp ? k : 2 * stepsUp - k;
        const int note = start + 12 * (degree / 7) + scale[degree % 7];
        const float shape = std::sin (juce::MathConstants<float>::pi * (float) k / (float) (total - 1));

        addNote (t0 + k * step, step * 1.3, note, vary (0.3f + 0.65f * shape, 0.05f));
    }

    const double length = total * step;
    addNote (t0, length, start - 12, 0.6f);
    addNote (t0, length, start - 24, 0.5f);
    return t0 + length + 0.5;
}

// Pedal down, a deep bass note, then a sparse high melody ringing over it.
double DemoNoteSource::phraseSustained (double t0)
{
    static constexpr int pentatonic[] = { 0, 2, 4, 7, 9 };

    addPedal (t0, true);

    const int bass = lowestNote + random.nextInt (12);
    addNote (t0 + 0.02, 0.5, bass, vary (0.85f, 0.1f));
    addNote (t0 + 0.02, 0.5, bass + 12, vary (0.7f, 0.1f));

    double t = t0 + 0.6;

    for (int i = 0; i < 8; ++i)
    {
        const int note = 72 + 12 * random.nextInt (3) + pentatonic[random.nextInt (5)];
        addNote (t, 0.12 + random.nextDouble() * 0.2, juce::jmin (note, highestNote), vary (0.45f, 0.25f));
        t += 0.35 + random.nextDouble() * 0.45;
    }

    const double pedalUp = t + 1.5;
    addPedal (pedalUp, false);
    return pedalUp + 0.4;
}

// Pedalled arpeggio across the full range A0..C8, then both extremes struck together.
double DemoNoteSource::phraseSweep (double t0)
{
    static constexpr int chordShapes[3][4] = { { 0, 4, 7, 11 }, { 0, 3, 7, 10 }, { 0, 4, 7, 9 } };
    const auto& shape = chordShapes[random.nextInt (3)];
    const int root = random.nextInt (12);

    addPedal (t0, true);

    const double step = 0.026;
    double t = t0;

    for (int note = lowestNote; note <= highestNote; ++note)
    {
        const int pc = ((note - root) % 12 + 12) % 12;
        const bool inChord = std::find (std::begin (shape), std::end (shape), pc) != std::end (shape);

        if (! inChord && note != lowestNote && note != highestNote)
            continue;

        addNote (t, 0.18, note, 0.35f + 0.6f * (float) (note - lowestNote) / (float) (highestNote - lowestNote));
        t += step;
    }

    const double crash = t + 0.25;
    addNote (crash, 1.2, lowestNote, 1.0f);
    addNote (crash, 1.2, lowestNote + 12, 0.9f);
    addNote (crash, 1.2, highestNote - 12, 0.9f);
    addNote (crash, 1.2, highestNote, 1.0f);

    addPedal (crash + 2.2, false);
    return crash + 2.6;
}
} // namespace glitter
