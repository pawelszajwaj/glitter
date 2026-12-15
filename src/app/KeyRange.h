#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace glitter
{
/** The visible piano range: 88, 76 or 61 keys. Both ends are white keys, as
    render::KeyboardLayout::setRange() requires.

      88 keys  A0 (21) .. C8 (108)   full piano
      76 keys  E1 (28) .. G7 (103)
      61 keys  C2 (36) .. C7 (96)
*/
struct KeyRange
{
    int numKeys = 88;
    int lowestNote = 21;
    int highestNote = 108;

    static KeyRange keys88() noexcept   { return { 88, 21, 108 }; }
    static KeyRange keys76() noexcept   { return { 76, 28, 103 }; }
    static KeyRange keys61() noexcept   { return { 61, 36, 96 }; }

    /** 88, 76 or 61; anything else gives 88. */
    static KeyRange fromNumKeys (int keys) noexcept
    {
        switch (keys)
        {
            case 76: return keys76();
            case 61: return keys61();
            default: return keys88();
        }
    }

    /** Every supported range, largest first. */
    static constexpr int supportedNumKeys[] = { 88, 76, 61 };

    juce::String getDescription() const
    {
        return juce::String (numKeys) + " keys ("
             + juce::MidiMessage::getMidiNoteName (lowestNote, true, true, 4) + " - "
             + juce::MidiMessage::getMidiNoteName (highestNote, true, true, 4) + ")";
    }

    bool operator== (const KeyRange& other) const noexcept
    {
        return numKeys == other.numKeys && lowestNote == other.lowestNote && highestNote == other.highestNote;
    }
};
} // namespace glitter
