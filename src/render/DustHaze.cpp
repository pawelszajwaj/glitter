#include "DustHaze.h"

#include <algorithm>
#include <cmath>

namespace glitter::render
{
void DustHaze::begin (float x, float y, float width, float height) noexcept
{
    x0 = x;
    y0 = y;
    w = std::max (1.0f, width);
    h = std::max (1.0f, height);

    for (auto& c : cells)
        c.count = c.r = c.g = c.b = 0.0f;
}

void DustHaze::add (float px, float py, float weight, float r, float g, float b) noexcept
{
    const int col = (int) std::floor ((px - x0) / w * columns);
    const int row = (int) std::floor ((py - y0) / h * rows);

    if (col < 0 || col >= columns || row < 0 || row >= rows || weight <= 0.0f)
        return;

    auto& c = cells[index (col, row)];
    c.count += weight;
    c.r += r * weight;
    c.g += g * weight;
    c.b += b * weight;
}

void DustHaze::finish (float dt) noexcept
{
    if (dt <= 0.0f)
        return;

    const float up = 1.0f - std::exp (-dt / 0.6f);
    const float down = 1.0f - std::exp (-dt / 1.2f);

    for (auto& c : cells)
    {
        const float target = 1.0f - std::exp (-c.count / fullWeight);
        const bool wasDark = c.glow < 0.02f;
        c.glow += (target - c.glow) * (target > c.glow ? up : down);

        if (c.count > 0.0f)
        {
            // Colour follows the grains in the cell; with no grains it keeps the last one.
            // A cell lighting up from dark takes the colour at once (no fade in from black).
            const float inv = 1.0f / c.count;
            const float k = wasDark ? 1.0f : up;
            c.cr += (c.r * inv - c.cr) * k;
            c.cg += (c.g * inv - c.cg) * k;
            c.cb += (c.b * inv - c.cb) * k;
        }
    }
}

Rgba DustHaze::colourAt (int column, int row) const noexcept
{
    const auto& c = cells[index (column, row)];
    return { c.cr, c.cg, c.cb, 1.0f };
}
} // namespace glitter::render
