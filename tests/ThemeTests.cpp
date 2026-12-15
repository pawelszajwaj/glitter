#include "render/RenderSettings.h"
#include "render/Theme.h"

#include <cmath>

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

        testColourModes();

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

private:
    // RGB -> HSV (hue in turns), independent of Theme::fromHsv.
    static float maxOf (Rgba c)   { return juce::jmax (c.r, c.g, c.b); }
    static float minOf (Rgba c)   { return juce::jmin (c.r, c.g, c.b); }

    static float saturationOf (Rgba c)
    {
        const auto mx = maxOf (c);
        return mx <= 0.0f ? 0.0f : (mx - minOf (c)) / mx;
    }

    static float hueOf (Rgba c)
    {
        const auto mx = maxOf (c), d = mx - minOf (c);

        if (d <= 0.0f)
            return 0.0f;

        float h = 0.0f;
        if (mx == c.r)       h = std::fmod ((c.g - c.b) / d, 6.0f);
        else if (mx == c.g)  h = (c.b - c.r) / d + 2.0f;
        else                 h = (c.r - c.g) / d + 4.0f;

        h /= 6.0f;
        return h < 0.0f ? h + 1.0f : h;
    }

    void expectSameColour (Rgba a, Rgba b, const juce::String& what)
    {
        expectWithinAbsoluteError (a.r, b.r, 1.0e-4f, what);
        expectWithinAbsoluteError (a.g, b.g, 1.0e-4f, what);
        expectWithinAbsoluteError (a.b, b.b, 1.0e-4f, what);
        expectWithinAbsoluteError (a.a, b.a, 1.0e-4f, what);
    }

    void testColourModes()
    {
        beginTest ("fromHsv: primaries, wrap-around, grey at zero saturation");
        {
            expectSameColour (Theme::fromHsv (0.0f, 1.0f, 1.0f), { 1, 0, 0, 1 }, "red");
            expectSameColour (Theme::fromHsv (1.0f / 3.0f, 1.0f, 1.0f), { 0, 1, 0, 1 }, "green");
            expectSameColour (Theme::fromHsv (2.0f / 3.0f, 1.0f, 1.0f), { 0, 0, 1, 1 }, "blue");
            expectSameColour (Theme::fromHsv (1.25f, 0.5f, 0.8f), Theme::fromHsv (0.25f, 0.5f, 0.8f), "wraps");
            expectSameColour (Theme::fromHsv (-0.75f, 0.5f, 0.8f), Theme::fromHsv (0.25f, 0.5f, 0.8f), "negative wraps");
            expectSameColour (Theme::fromHsv (0.4f, 0.0f, 0.5f), { 0.5f, 0.5f, 0.5f, 1 }, "grey");
        }

        beginTest ("rainbow: hue sweeps from hueStart to hueStart + hueSpan across the visible keys");
        {
            auto t = Theme::midnight();
            t.colouring = Theme::NoteColouring::rainbow;
            t.hueStart = 0.0f;
            t.hueSpan = 0.8f;
            t.hueSaturation = 1.0f;
            t.hueBrightness = 1.0f;

            expectSameColour (t.getNoteColour (21, 21, 108), { 1, 0, 0, 1 }, "lowest key red");
            expectWithinAbsoluteError (hueOf (t.getNoteColour (108, 21, 108)), 0.8f, 0.01f, "highest key violet");
            expectWithinAbsoluteError (hueOf (t.getNoteColour (48, 36, 60)), 0.4f, 0.01f, "follows the visible range");
            expectSameColour (t.getNoteColour (0, 21, 108), t.getNoteColour (21, 21, 108), "clamped below");

            float previous = -1.0f;
            for (int n = 21; n <= 108; ++n)
            {
                const auto h = hueOf (t.getNoteColour (n, 21, 108));
                expect (h >= previous - 1.0e-4f, "hue rises with pitch");
                previous = h;
            }

            t.hueSaturation = 0.3f;
            t.hueBrightness = 0.6f;
            const auto c = t.getNoteColour (60, 21, 108);
            expectWithinAbsoluteError (saturationOf (c), 0.3f, 0.01f);
            expectWithinAbsoluteError (maxOf (c), 0.6f, 0.01f);
            expect (! t.isVelocityDependent());
        }

        beginTest ("velocity: palette[0] at the softest, palette[3] at the hardest");
        {
            auto t = Theme::aurora();
            t.colouring = Theme::NoteColouring::velocity;
            expect (t.isVelocityDependent());
            expect (t.getNoteColour (60, 21, 108, 0.0f) == t.palette[0]);
            expect (t.getNoteColour (60, 21, 108, 1.0f) == t.palette[3]);
            expect (t.getNoteColour (30, 21, 108, 1.0f) == t.palette[3], "pitch does not matter");
            expect (t.getNoteColour (60, 21, 108, -1.0f) == t.palette[0], "clamped");
            expect (t.getNoteColour (60, 21, 108, 2.0f) == t.palette[3], "clamped");
            expectSameColour (t.getNoteColour (60, 21, 108, 1.0f / 3.0f), t.palette[1], "a third: palette[1]");
            expectSameColour (t.getNoteColour (60, 21, 108), t.getNoteColour (60, 21, 108, Theme::typicalVelocity),
                              "without a velocity: the typical one");
        }

        beginTest ("pitchClass: 12 distinct colours, octaves share them, C at hueStart");
        {
            auto t = Theme::midnight();
            t.colouring = Theme::NoteColouring::pitchClass;
            t.hueStart = 0.0f;
            t.hueSaturation = 1.0f;
            t.hueBrightness = 1.0f;

            expectSameColour (t.getNoteColour (60, 21, 108), { 1, 0, 0, 1 }, "C red");

            for (int pc = 0; pc < 12; ++pc)
            {
                for (int octave = 0; octave < 10; ++octave)
                    if (pc + 12 * octave < 128)
                        expect (t.getNoteColour (pc + 12 * octave, 21, 108) == t.getNoteColour (pc, 21, 108), "octaves share");

                for (int other = pc + 1; other < 12; ++other)
                    expect (! (t.getNoteColour (pc, 21, 108) == t.getNoteColour (other, 21, 108)), "names differ");
            }

            expect (t.getNoteColour (61, 0, 127) == t.getNoteColour (61, 50, 70), "range does not matter");
            expect (t.getNoteColour (61, 0, 127, 0.1f) == t.getNoteColour (61, 0, 127, 0.9f), "velocity does not matter");
        }

        beginTest ("velocity is ignored by the other modes");
        {
            for (auto c : { Theme::NoteColouring::single, Theme::NoteColouring::gradient,
                            Theme::NoteColouring::hands, Theme::NoteColouring::rainbow })
            {
                auto t = Theme::aurora();
                t.colouring = c;
                expect (t.getNoteColour (70, 21, 108, 0.05f) == t.getNoteColour (70, 21, 108, 1.0f));
                expect (! t.isVelocityDependent());
            }
        }

        beginTest ("colouring names round-trip; unknown keeps the fallback");
        {
            for (auto c : Theme::allColourings)
                expect (Theme::colouringFromName (Theme::getColouringName (c), Theme::NoteColouring::single) == c);

            expect (Theme::colouringFromName ("PITCHCLASS", Theme::NoteColouring::single) == Theme::NoteColouring::pitchClass);
            expect (Theme::colouringFromName ("nope", Theme::NoteColouring::hands) == Theme::NoteColouring::hands);
        }

        beginTest ("JSON: new modes and hue fields round-trip exactly");
        {
            for (auto c : Theme::allColourings)
            {
                auto t = Theme::dusk();
                t.colouring = c;
                t.hueStart = 0.95f;
                t.hueSpan = -0.6f;
                t.hueSaturation = 0.37f;
                t.hueBrightness = 0.83f;

                const auto back = Theme::fromVar (juce::JSON::parse (juce::JSON::toString (t.toVar())));
                expect (back == t, Theme::getColouringName (c));
            }
        }

        beginTest ("JSON: old files (no hue fields) keep the base's defaults; values are clamped");
        {
            const auto old = Theme::fromVar (juce::JSON::parse (R"({ "base": "Aurora", "colouring": "single" })"));
            expect (old.colouring == Theme::NoteColouring::single);
            expect (old.hueStart == Theme::aurora().hueStart && old.hueSpan == Theme::aurora().hueSpan);
            expect (old.hueSaturation == Theme::aurora().hueSaturation && old.hueBrightness == Theme::aurora().hueBrightness);

            const auto t = Theme::fromVar (juce::JSON::parse (
                R"({ "colouring": "rainbow", "hueStart": 5, "hueSpan": -3, "hueSaturation": 2, "hueBrightness": "x" })"));
            expect (t.colouring == Theme::NoteColouring::rainbow);
            expect (t.hueStart == 1.0f && t.hueSpan == -1.0f && t.hueSaturation == 1.0f);
            expect (t.hueBrightness == Theme::midnight().hueBrightness, "wrong type: default");

            const auto v = Theme::fromVar (juce::JSON::parse (R"({ "colouring": "Velocity" })"));
            expect (v.colouring == Theme::NoteColouring::velocity);
        }
    }
};

static ThemeTests themeTests;
} // namespace glitter::render
