#pragma once

#include "core/KeyboardState.h"

#include <array>
#include <cstdint>

namespace glitter::render
{
/** One struck note, as a span of time: pressed at `start`, finger lifted at `release`,
    stopped sounding at `end` (release, or later if the pedal held it).

    While `released` / `ended` are false the matching time is still open (the note is held /
    still sounding).
*/
struct NoteTrail
{
    double start = 0.0;
    double release = 0.0;
    double end = 0.0;
    float velocity = 0.0f;
    int note = 0;
    bool released = false;
    bool ended = false;
};

/** Turns KeyboardState into a list of NoteTrails, one per key strike.

    Logic only (no GL), so it is unit-tested. Called once per frame on the GL thread:
    update() spots new strikes through Key::pressCount (so a key struck twice is two trails,
    even if both strikes landed within one frame — the earlier one then gets zero length),
    and fills in release / end times as they happen. Fixed capacity, no allocation; when
    full, the oldest trail is recycled.
*/
class NoteTrailTracker
{
public:
    static constexpr int capacity = 2048;

    NoteTrailTracker() noexcept;

    /** Applies the current keyboard state. Notes outside [lowestNote, highestNote] are ignored. */
    void update (const KeyboardState& keyboard, int lowestNote, int highestNote) noexcept;

    /** Drops every trail that stopped sounding before `time`. */
    void removeEndedBefore (double time) noexcept;

    /** Forgets everything (keeps the press counts seen so far). */
    void clear() noexcept;

    int size() const noexcept                              { return count; }
    const NoteTrail& operator[] (int index) const noexcept { return trails[static_cast<size_t> (index)]; }
    const NoteTrail* begin() const noexcept                { return trails.data(); }
    const NoteTrail* end() const noexcept                  { return trails.data() + count; }

private:
    static constexpr int numNotes = KeyboardState::numNotes;

    std::array<NoteTrail, capacity> trails {};
    int count = 0;
    std::array<int, numNotes> openTrail {};               // index of the note's still-sounding trail, or -1
    std::array<std::uint32_t, numNotes> seenPressCount {};

    int allocate() noexcept;
    void removeAt (int index) noexcept;
};
} // namespace glitter::render
