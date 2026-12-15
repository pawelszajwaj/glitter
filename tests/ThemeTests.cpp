#include "render/RenderSettings.h"
#include "render/Theme.h"

namespace glitter::render
{
class ThemeTests final : public juce::UnitTest
{
public:
    ThemeTests() : juce::UnitTest ("Theme", "Glitter") {}

    void runTest() override
    {
        beginTest ("gradient runs from palette[0] to palette[3] across the visible range");
        {
            auto t = Theme::midnight();
            t.colouring = Theme::NoteColouring::gradient;
            expect (t.getNoteColour (21, 21, 108) == t.palette[0]);
            expect (t.getNoteColour (108, 21, 108) == t.palette[3]);
            expect (t.getNoteColour (0, 21, 108) == t.palette[0], "clamped below the range");
            expect (t.getNoteColour (127, 21, 108) == t.palette[3], "clamped above the range");

            const auto mid = t.getNoteColour (50, 21, 108);   // a third of the way: palette[1]
            expectWithinAbsoluteError (mid.g, t.palette[1].g, 0.01f);
        }

        beginTest ("hands split at splitNote");
        {
            auto t = Theme::dusk();
            expect (t.colouring == Theme::NoteColouring::hands);
            expect (t.getNoteColour (59, 21, 108) == t.leftHand);
            expect (t.getNoteColour (60, 21, 108) == t.rightHand);
        }

        beginTest ("single colour");
        {
            auto t = Theme::mono();
            expect (t.getNoteColour (21, 21, 108) == t.palette[0]);
            expect (t.getNoteColour (100, 21, 108) == t.palette[0]);
        }

        beginTest ("pedal display: names round-trip, unknown gives held");
        {
            using RS = glitter::render::RenderSettings;
            using P = RS::PedalDisplay;

            for (auto p : { P::off, P::held, P::lines })
                expect (RS::pedalDisplayFromString (RS::toString (p)) == p);

            expect (RS::pedalDisplayFromString ("LINES") == P::lines);
            expect (RS::pedalDisplayFromString ("") == P::held);
            expect (RS::pedalDisplayFromString ("nonsense") == P::held);
            expect (RS {}.pedal == P::held);
        }

        beginTest ("built-in themes: named, unique, findable, sane");
        {
            const auto themes = Theme::getBuiltInThemes();
            expect (themes[0].name == Theme::midnight().name, "default first");

            for (size_t i = 0; i < themes.size(); ++i)
            {
                const auto& t = themes[i];
                expect (t.name.isNotEmpty());
                expect (Theme::getBuiltInTheme (t.name.toUpperCase()).name == t.name);
                expect (t.bloomThreshold > 0.0f && t.bloomIntensity >= 0.0f);

                for (size_t j = i + 1; j < themes.size(); ++j)
                    expect (themes[j].name != t.name);
            }

            expect (Theme::getBuiltInTheme ("no such theme").name == Theme::midnight().name);
        }
    }
};

static ThemeTests themeTests;
} // namespace glitter::render
