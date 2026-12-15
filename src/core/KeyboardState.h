#pragma once

#include "NoteEvent.h"

#include <array>
#include <cstdint>

namespace glitter
{
class NoteEventQueue;

/** What every key and the sustain pedal are doing right now, built by applying NoteEvents
    in order.

    Owned and used by the render thread only (not thread-safe). Once per frame the renderer
    calls drain() to apply everything waiting in the NoteEventQueue, then draws from
    getKey() / isPedalDown(). No allocation anywhere.

    Per-key lifecycle:
      NoteOn            -> down, velocity/pressTime set, pressCount++
      NoteOff, no pedal -> up; releaseTime = endTime = event time
      NoteOff, pedal    -> up but `sustained` (still sounding); releaseTime = event time
      pedal up          -> every sustained key stops; endTime = pedal-up time
      NoteOn while sustained (re-strike) -> down again, sustained cleared
*/
class KeyboardState
{
public:
    static constexpr int numNotes = 128;

    struct Key
    {
        bool down = false;          // finger is on the key
        bool sustained = false;     // finger is up, but the pedal keeps the note sounding
        float velocity = 0.0f;      // 0–1, velocity of the latest NoteOn (kept after release)
        double pressTime = 0.0;     // timestamp of the latest NoteOn
        double releaseTime = 0.0;   // timestamp of the latest NoteOff (finger lifted)
        double endTime = 0.0;       // when the note last stopped sounding (key up or pedal up)
        std::uint32_t pressCount = 0; // increments on every NoteOn; lets layers spot new strikes
                                      // even if a key was pressed twice within one frame

        bool isSounding() const noexcept { return down || sustained; }
    };

    KeyboardState() = default;

    /** Applies one event. Out-of-range notes are ignored. */
    void apply (const NoteEvent& event) noexcept;

    /** Pops and applies every event waiting in the queue. Returns how many were applied.
        Must run on the queue's consumer thread. */
    int drain (NoteEventQueue& queue) noexcept;

    /** State of one key, note 0–127. */
    const Key& getKey (int note) const noexcept;

    bool isPedalDown() const noexcept            { return pedalDown; }
    double getPedalChangeTime() const noexcept   { return pedalChangeTime; }

    /** Number of keys currently down or sustained. */
    int getNumSounding() const noexcept;

    /** Timestamp of the most recently applied event (0 if none yet). */
    double getLastEventTime() const noexcept     { return lastEventTime; }

    /** Releases everything (keys up, pedal up, nothing sustained); keeps pressCounts. */
    void releaseAll (double time) noexcept;

private:
    std::array<Key, numNotes> keys {};
    bool pedalDown = false;
    double pedalChangeTime = 0.0;
    double lastEventTime = 0.0;

    void setPedal (bool down, double time) noexcept;
};
} // namespace glitter
