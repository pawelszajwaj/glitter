#include "ColourHistory.h"

namespace glitter::render
{
void ColourHistory::push (double time, const Rgba& colour) noexcept
{
    if (count > 0)
    {
        const double last = get (0).time;

        if (time < last)
            count = 0;              // time went backwards: start again
        else if (time - last < step)
            return;
    }

    newest = (newest + 1) % capacity;
    samples[static_cast<size_t> (newest)] = { time, colour };
    count = count < capacity ? count + 1 : capacity;
}

Rgba ColourHistory::at (double time, const Rgba& fallback) const noexcept
{
    if (count == 0)
        return fallback;

    if (time >= get (0).time)
        return get (0).colour;

    for (int age = 1; age < count; ++age)
    {
        const auto& older = get (age);

        if (time >= older.time)
        {
            const auto& newer = get (age - 1);
            const double span = newer.time - older.time;
            const float t = span > 0.0 ? (float) ((time - older.time) / span) : 1.0f;
            return older.colour.interpolatedWith (newer.colour, t);
        }
    }

    return get (count - 1).colour;
}
} // namespace glitter::render
