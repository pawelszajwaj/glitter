#include "app/KeyRange.h"

namespace glitter
{
class KeyRangeTests final : public juce::UnitTest
{
public:
    KeyRangeTests() : juce::UnitTest ("KeyRange", "Glitter") {}

    void runTest() override
    {
        beginTest ("supported ranges have the right number of keys and white ends");
        {
            for (auto keys : KeyRange::supportedNumKeys)
            {
                const auto range = KeyRange::fromNumKeys (keys);
                expectEquals (range.numKeys, keys);
                expectEquals (range.highestNote - range.lowestNote + 1, keys);
                expect (! isBlack (range.lowestNote) && ! isBlack (range.highestNote));
            }
        }

        beginTest ("unknown sizes fall back to 88");
        {
            expect (KeyRange::fromNumKeys (0) == KeyRange::keys88());
            expect (KeyRange::fromNumKeys (49) == KeyRange::keys88());
            expectEquals (KeyRange::keys88().lowestNote, 21);
            expectEquals (KeyRange::keys88().highestNote, 108);
        }
    }

private:
    static bool isBlack (int note)
    {
        const auto pc = note % 12;
        return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
    }
};

static KeyRangeTests keyRangeTests;
} // namespace glitter
