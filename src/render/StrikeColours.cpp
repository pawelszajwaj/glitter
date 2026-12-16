#include "StrikeColours.h"

namespace glitter::render
{
StrikeColours::StrikeColours() noexcept = default;

void StrikeColours::record (int note, double pressTime, Rgba colour) noexcept
{
    if (note < 0 || note >= numNotes)
        return;

    const auto n = static_cast<size_t> (note);
    auto& slot = entries[n][static_cast<size_t> (next[n])];
    slot = { pressTime, colour, true };
    next[n] = (next[n] + 1) % perNote;
}

Rgba StrikeColours::find (int note, double pressTime, Rgba fallback) const noexcept
{
    if (note < 0 || note >= numNotes)
        return fallback;

    const auto n = static_cast<size_t> (note);

    // Newest first: a note is usually looked up shortly after its strike.
    for (int i = 1; i <= perNote; ++i)
    {
        const auto& e = entries[n][static_cast<size_t> ((next[n] - i + perNote) % perNote)];

        if (e.used && e.pressTime == pressTime)
            return e.colour;
    }

    return fallback;
}

void StrikeColours::clear() noexcept
{
    for (auto& note : entries)
        note.fill ({});

    next.fill (0);
}
} // namespace glitter::render
