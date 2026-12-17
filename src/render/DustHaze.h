#pragma once

#include "Rgba.h"

#include <array>

namespace glitter::render
{
/** Where dust gathers, a soft glow (V-019 `haze`). A coarse grid over the view counts the dust
    in each cell every frame (weighted by brightness, with its colour); the glow per cell eases
    towards that count, so dense areas glow gently and the glow follows the dust smoothly.
    Fixed size, never allocates. Logic only, unit-tested. */
class DustHaze
{
public:
    static constexpr int columns = 32, rows = 18;

    /** Starts a frame over the area (x, y, width, height) in pixels: clears the counts. */
    void begin (float x, float y, float width, float height) noexcept;

    /** Counts a grain at (px, py) with `weight` (its brightness) and colour. Outside: ignored. */
    void add (float px, float py, float weight, float r, float g, float b) noexcept;

    /** Eases each cell's glow towards its count (time constant ~0.6 s up, ~1.2 s down). */
    void finish (float dt) noexcept;

    /** 0–1: how strongly cell (column, row) glows. Saturates softly as the dust gets dense. */
    float glowAt (int column, int row) const noexcept   { return cells[index (column, row)].glow; }
    Rgba colourAt (int column, int row) const noexcept;

    float cellWidth() const noexcept    { return w / columns; }
    float cellHeight() const noexcept   { return h / rows; }
    float centreX (int column) const noexcept   { return x0 + (column + 0.5f) * cellWidth(); }
    float centreY (int row) const noexcept      { return y0 + (row + 0.5f) * cellHeight(); }

    /** Grain weight (sum of brightness) at which a cell is ~63 % lit. */
    static constexpr float fullWeight = 14.0f;

    void clear() noexcept   { cells = {}; }

private:
    struct Cell
    {
        float count = 0.0f, r = 0.0f, g = 0.0f, b = 0.0f;   // this frame
        float glow = 0.0f, cr = 0.0f, cg = 0.0f, cb = 0.0f; // eased
    };

    std::array<Cell, columns * rows> cells {};
    float x0 = 0.0f, y0 = 0.0f, w = 1.0f, h = 1.0f;

    static size_t index (int column, int row) noexcept   { return static_cast<size_t> (row * columns + column); }
};
} // namespace glitter::render
