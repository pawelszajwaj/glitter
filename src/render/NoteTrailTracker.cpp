#include "NoteTrailTracker.h"

namespace glitter::render
{
NoteTrailTracker::NoteTrailTracker() noexcept
{
    openTrail.fill (-1);
}

void NoteTrailTracker::update (const KeyboardState& keyboard, int lowestNote, int highestNote) noexcept
{
    lowestNote = juce::jlimit (0, numNotes - 1, lowestNote);
    highestNote = juce::jlimit (0, numNotes - 1, highestNote);

    for (int n = lowestNote; n <= highestNote; ++n)
    {
        const auto& key = keyboard.getKey (n);
        const auto idx = static_cast<size_t> (n);

        if (key.pressCount != seenPressCount[idx])
        {
            seenPressCount[idx] = key.pressCount;

            // A new strike ends the previous one, whatever state it was in.
            if (openTrail[idx] >= 0)
            {
                auto& old = trails[static_cast<size_t> (openTrail[idx])];

                if (! old.released)
                {
                    old.released = true;
                    old.release = juce::jmax (old.start, key.pressTime);
                }

                old.ended = true;
                old.end = juce::jmax (old.release, key.pressTime);
                openTrail[idx] = -1;
            }

            const int slot = allocate();
            auto& t = trails[static_cast<size_t> (slot)];
            t = {};
            t.note = n;
            t.start = key.pressTime;
            t.velocity = key.velocity;
            openTrail[idx] = slot;
        }

        if (openTrail[idx] < 0)
            continue;

        auto& t = trails[static_cast<size_t> (openTrail[idx])];

        if (! key.down && ! t.released)
        {
            t.released = true;
            t.release = juce::jmax (t.start, key.releaseTime);
        }

        if (! key.isSounding())
        {
            if (! t.released)   // e.g. KeyboardState::releaseAll()
            {
                t.released = true;
                t.release = juce::jmax (t.start, key.endTime);
            }

            t.ended = true;
            t.end = juce::jmax (t.release, key.endTime);
            openTrail[idx] = -1;
        }
    }
}

void NoteTrailTracker::removeEndedBefore (double time) noexcept
{
    for (int i = count; --i >= 0;)
    {
        const auto& t = trails[static_cast<size_t> (i)];

        if (t.ended && t.end < time)
            removeAt (i);
    }
}

void NoteTrailTracker::clear() noexcept
{
    count = 0;
    openTrail.fill (-1);
}

int NoteTrailTracker::allocate() noexcept
{
    if (count < capacity)
        return count++;

    // Full: recycle the trail that ended longest ago (or, if none has ended, started first).
    const auto isOlder = [] (const NoteTrail& a, const NoteTrail& b)
    {
        if (a.ended != b.ended)
            return a.ended;

        return a.ended ? a.end < b.end : a.start < b.start;
    };

    int victim = 0;

    for (int i = 1; i < count; ++i)
        if (isOlder (trails[static_cast<size_t> (i)], trails[static_cast<size_t> (victim)]))
            victim = i;

    const auto& v = trails[static_cast<size_t> (victim)];

    if (! v.ended)
        openTrail[static_cast<size_t> (v.note)] = -1;

    return victim;
}

void NoteTrailTracker::removeAt (int index) noexcept
{
    const auto& gone = trails[static_cast<size_t> (index)];

    if (! gone.ended && openTrail[static_cast<size_t> (gone.note)] == index)
        openTrail[static_cast<size_t> (gone.note)] = -1;

    const int last = --count;

    if (index != last)
    {
        trails[static_cast<size_t> (index)] = trails[static_cast<size_t> (last)];
        const auto& moved = trails[static_cast<size_t> (index)];

        if (! moved.ended && openTrail[static_cast<size_t> (moved.note)] == last)
            openTrail[static_cast<size_t> (moved.note)] = index;
    }
}
} // namespace glitter::render
