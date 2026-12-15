#include "KeyboardLayout.h"

#include <cmath>

namespace glitter::render
{
namespace
{
constexpr float blackKeyWidthRatio = 0.58f;

// Black keys don't sit exactly on the boundary between their white neighbours: in the
// C-D-E group they lean outwards, in F-G-A-B they spread around G#. Offset of the black
// key's centre from that boundary, in white-key widths, indexed by pitch class.
constexpr float blackKeyOffset[12] = { 0.0f, -0.10f, 0.0f, 0.10f, 0.0f, 0.0f, -0.13f, 0.0f, 0.0f, 0.0f, 0.13f, 0.0f };
} // namespace

bool KeyboardLayout::isBlackKey (int note) noexcept
{
    const int pc = ((note % 12) + 12) % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

KeyboardLayout::KeyboardLayout()
{
    update();
}

void KeyboardLayout::setRange (int lowestNote, int highestNote)
{
    jassert (lowestNote >= 0 && highestNote < numNotes && lowestNote < highestNote);
    jassert (! isBlackKey (lowestNote) && ! isBlackKey (highestNote));

    lowest = lowestNote;
    highest = highestNote;
    update();
}

void KeyboardLayout::setBounds (juce::Rectangle<float> area)
{
    bounds = area;
    update();
}

juce::Rectangle<float> KeyboardLayout::getKeyBounds (int note) const noexcept
{
    return isVisible (note) ? keyBounds[static_cast<size_t> (note)] : juce::Rectangle<float>();
}

void KeyboardLayout::update()
{
    keyBounds.fill ({});

    int numWhite = 0;
    for (int n = lowest; n <= highest; ++n)
        if (! isBlackKey (n))
            ++numWhite;

    if (numWhite == 0 || bounds.isEmpty())
    {
        whiteKeyWidth = 0.0f;
        return;
    }

    whiteKeyWidth = bounds.getWidth() / (float) numWhite;

    const auto left = bounds.getX();
    const auto top = std::round (bounds.getY());
    const auto bottom = std::round (bounds.getBottom());
    const auto blackBottom = std::round (top + (bottom - top) * blackKeyHeightRatio);
    const auto blackWidth = whiteKeyWidth * blackKeyWidthRatio;

    int whiteIndex = 0;

    for (int n = lowest; n <= highest; ++n)
    {
        if (isBlackKey (n))
        {
            // Boundary between the previous white key (index whiteIndex - 1) and the next.
            const auto centre = left + (float) whiteIndex * whiteKeyWidth
                                + blackKeyOffset[n % 12] * whiteKeyWidth;
            const auto x1 = std::round (centre - blackWidth * 0.5f);
            const auto x2 = std::round (centre + blackWidth * 0.5f);
            keyBounds[static_cast<size_t> (n)] = { x1, top, x2 - x1, blackBottom - top };
        }
        else
        {
            const auto x1 = std::round (left + (float) whiteIndex * whiteKeyWidth);
            const auto x2 = std::round (left + (float) (whiteIndex + 1) * whiteKeyWidth);
            keyBounds[static_cast<size_t> (n)] = { x1, top, x2 - x1, bottom - top };
            ++whiteIndex;
        }
    }
}
} // namespace glitter::render
