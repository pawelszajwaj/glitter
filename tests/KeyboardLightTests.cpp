#include "render/KeyboardLight.h"

#include <juce_core/juce_core.h>

namespace glitter::render
{
class KeyboardLightTests final : public juce::UnitTest
{
public:
    KeyboardLightTests() : juce::UnitTest ("KeyboardLight", "Glitter") {}

    void runTest() override
    {
        using L = KeyboardLight;

        beginTest ("rim units follow the window height and the DPI scale");
        expectWithinAbsoluteError (L::unitPixels (1.0f, 1080.0f), 1.0f, 1.0e-6f);
        expectWithinAbsoluteError (L::unitPixels (1.0f, 2160.0f), 2.0f, 1.0e-6f);
        expectWithinAbsoluteError (L::unitPixels (1.5f, 1080.0f), 1.5f, 1.0e-6f);
        expectWithinAbsoluteError (L::unitPixels (1.0f, 300.0f), 1.0f, 1.0e-6f);

        beginTest ("react 0 leaves the rim steady; react 1 goes x0.4 .. x1.6");
        expectWithinAbsoluteError (L::musicFactor (0.0f, 0.0f), 1.0f, 1.0e-6f);
        expectWithinAbsoluteError (L::musicFactor (0.0f, 1.0f), 1.0f, 1.0e-6f);
        expectWithinAbsoluteError (L::musicFactor (1.0f, 0.0f), 0.4f, 1.0e-6f);
        expectWithinAbsoluteError (L::musicFactor (1.0f, 1.0f), 1.6f, 1.0e-6f);
        expect (L::musicFactor (2.0f, 0.0f) >= 0.1f);

        beginTest ("a lit key brightens the rim above it, softly, and only nearby");
        expectWithinAbsoluteError (L::rimBoost (0.0f, 20.0f, 0.8f), 0.8f, 1.0e-6f);
        expect (L::rimBoost (10.0f, 20.0f, 1.0f) < 1.0f);
        expect (L::rimBoost (10.0f, 20.0f, 1.0f) > L::rimBoost (20.0f, 20.0f, 1.0f));
        expect (L::rimBoost (-10.0f, 20.0f, 1.0f) == L::rimBoost (10.0f, 20.0f, 1.0f));
        expect (L::rimBoost (60.0f, 20.0f, 1.0f) < 0.001f);
        expect (L::rimBoost (0.0f, 20.0f, 0.0f) == 0.0f);

        beginTest ("chords never push the rim boost past 1.5");
        expectWithinAbsoluteError (L::combineBoosts (0.5f), 0.5f, 1.0e-6f);
        expect (L::combineBoosts (1.0f) > L::combineBoosts (0.9f));
        expect (L::combineBoosts (100.0f) <= 1.5f);
        expect (L::combineBoosts (-1.0f) == 0.0f);

        beginTest ("pale tint: near white, leaning to the colour");
        {
            const Rgba blue { 0.2f, 0.3f, 1.0f, 0.5f };
            const auto pale = L::paleTint (blue, 0.4f);
            expect (pale.r > 0.6f && pale.g > 0.6f && pale.b > 0.99f);
            expect (pale.r < 1.0f);
            expect (pale.a == 1.0f);
            expect (L::paleTint (blue, 0.0f) == Rgba { 1.0f, 1.0f, 1.0f, 1.0f });
        }

        beginTest ("spill fades from the lit key to nothing, with no hard edge");
        expectWithinAbsoluteError (L::spillFalloff (0.0f), 1.0f, 1.0e-6f);
        expectWithinAbsoluteError (L::spillFalloff (1.0f), 0.0f, 1.0e-6f);
        expectWithinAbsoluteError (L::spillFalloff (0.5f), 0.5f, 1.0e-6f);
        expect (L::spillFalloff (0.25f) > L::spillFalloff (0.5f));
        expect (L::spillFalloff (0.05f) > 0.99f);   // flat at the key's edge
        expect (L::spillFalloff (0.95f) < 0.01f);   // and at the far end

        beginTest ("scaled light is opaque colour x intensity, never negative");
        expect (L::scaled ({ 1.0f, 0.5f, 0.0f, 0.3f }, 0.5f) == Rgba { 0.5f, 0.25f, 0.0f, 1.0f });
        expect (L::scaled ({ 1.0f, 1.0f, 1.0f, 1.0f }, -1.0f) == Rgba { 0.0f, 0.0f, 0.0f, 1.0f });
    }
};

static KeyboardLightTests keyboardLightTests;
} // namespace glitter::render
