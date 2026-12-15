#pragma once

#include <juce_graphics/juce_graphics.h>

#include <array>

namespace glitter::render
{
/** Geometry of the on-screen piano keyboard: where each key is, in physical pixels.

    Shared by every layer: the keyboard layer draws the keys, later layers (note trails,
    particles) use getKeyBounds() / getKeyCentreX() to place things above a key.
    Recomputed only when the bounds or range change; no allocation.
*/
class KeyboardLayout
{
public:
    static constexpr int numNotes = 128;
    static constexpr int piano88Lowest = 21;   // A0
    static constexpr int piano88Highest = 108; // C8

    static bool isBlackKey (int note) noexcept;

    KeyboardLayout();

    /** Sets the visible range. Both ends must be white keys (e.g. 21..108, 28..103, 36..96). */
    void setRange (int lowestNote, int highestNote);

    /** Sets the area the keyboard fills. Keys are snapped to whole pixels. */
    void setBounds (juce::Rectangle<float> area);

    juce::Rectangle<float> getBounds() const noexcept    { return bounds; }
    int getLowestNote() const noexcept                   { return lowest; }
    int getHighestNote() const noexcept                  { return highest; }
    bool isVisible (int note) const noexcept             { return note >= lowest && note <= highest; }
    float getWhiteKeyWidth() const noexcept              { return whiteKeyWidth; }

    /** Key rectangle (black keys are shorter and sit on top). Empty if out of range. */
    juce::Rectangle<float> getKeyBounds (int note) const noexcept;

    /** Horizontal centre of a key, for anything drawn above it. */
    float getKeyCentreX (int note) const noexcept        { return getKeyBounds (note).getCentreX(); }

    /** Height of black keys relative to white keys. */
    static constexpr float blackKeyHeightRatio = 0.63f;

private:
    int lowest = piano88Lowest, highest = piano88Highest;
    juce::Rectangle<float> bounds;
    float whiteKeyWidth = 0.0f;
    std::array<juce::Rectangle<float>, numNotes> keyBounds {};

    void update();
};
} // namespace glitter::render
