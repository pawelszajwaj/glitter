#include "KeyboardState.h"

#include "NoteEventQueue.h"

namespace glitter
{
void KeyboardState::apply (const NoteEvent& event) noexcept
{
    lastEventTime = event.timestamp;

    if (event.isSustain())
    {
        setPedal (event.isPedalDown(), event.timestamp);
        return;
    }

    if (event.note >= numNotes)
        return;

    auto& key = keys[event.note];

    if (event.isNoteOn())
    {
        key.down = true;
        key.sustained = false;
        key.velocity = juce::jlimit (0.0f, 1.0f, event.velocity);
        key.pressTime = event.timestamp;
        ++key.pressCount;
        return;
    }

    // NoteOff (or NoteOn with velocity 0)
    if (! key.down)
        return;

    key.down = false;
    key.releaseTime = event.timestamp;

    if (pedalDown)
    {
        key.sustained = true;
    }
    else
    {
        key.sustained = false;
        key.endTime = event.timestamp;
    }
}

int KeyboardState::drain (NoteEventQueue& queue) noexcept
{
    int count = 0;
    NoteEvent event;

    while (queue.pop (event))
    {
        apply (event);
        ++count;
    }

    return count;
}

const KeyboardState::Key& KeyboardState::getKey (int note) const noexcept
{
    jassert (note >= 0 && note < numNotes);
    return keys[static_cast<size_t> (juce::jlimit (0, numNotes - 1, note))];
}

int KeyboardState::getNumSounding() const noexcept
{
    int n = 0;

    for (const auto& key : keys)
        if (key.isSounding())
            ++n;

    return n;
}

void KeyboardState::releaseAll (double time) noexcept
{
    for (auto& key : keys)
    {
        if (key.down)
            key.releaseTime = time;

        if (key.isSounding())
            key.endTime = time;

        key.down = false;
        key.sustained = false;
    }

    pedalDown = false;
    pedalChangeTime = time;
}

void KeyboardState::setPedal (bool down, double time) noexcept
{
    if (down == pedalDown)
        return;

    pedalDown = down;
    pedalChangeTime = time;

    if (! down)
    {
        for (auto& key : keys)
        {
            if (key.sustained)
            {
                key.sustained = false;
                key.endTime = time;
            }
        }
    }
}
} // namespace glitter
