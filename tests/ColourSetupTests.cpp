#include "render/BuiltInSetups.h"

namespace glitter::render
{
/** V-002: the colour setups are registered in the 100s, sane, and survive JSON. */
class ColourSetupTests final : public juce::UnitTest
{
public:
    ColourSetupTests() : juce::UnitTest ("Colour setups", "Glitter") {}

    void runTest() override
    {
        const juce::StringArray expected { "Red", "Orange", "Gold", "Green", "Cyan", "Blue", "Violet", "Pink", "White",
                                           "Rainbow", "Neon", "Pastel", "Warm", "Cool", "Monochrome", "By note",
                                           "By velocity" };

        const auto all = BuiltInSetups::getAll();

        auto find = [&all] (const juce::String& setupName) -> const Setup*
        {
            for (const auto& s : all)
                if (s.name == setupName)
                    return &s;

            return nullptr;
        };

        beginTest ("every colour setup is built in, after the core setups, in order");
        {
            int previousIndex = -1;

            for (const auto& setupName : expected)
            {
                const auto* s = find (setupName);
                expect (s != nullptr, setupName);

                if (s == nullptr)
                    continue;

                const auto index = (int) (s - all.data());
                expect (index > previousIndex, setupName + " in cycle order");
                expect (index >= 2, setupName + " after Midnight and Aurora");
                previousIndex = index;

                expect (s->description.isNotEmpty(), setupName);
                expect (s->theme.name == setupName, setupName + ": theme named after the setup");
                const auto standard = Setup::getDefaultLayers();
                expect (s->layers.size() == standard.size(), setupName + ": the standard layers");

                for (size_t i = 0; i < juce::jmin (s->layers.size(), standard.size()); ++i)
                    expect (s->layers[i].type == standard[i].type && s->layers[i].enabled, setupName);
            }
        }

        beginTest ("colour setups use the intended colouring modes");
        {
            const auto colouring = [&find] (const char* setupName)
            {
                const auto* s = find (setupName);
                return s != nullptr ? s->theme.colouring : Theme::NoteColouring::gradient;
            };

            for (auto* setupName : { "Red", "Orange", "Gold", "Green", "Cyan", "Blue", "Violet", "Pink", "White" })
                expect (colouring (setupName) == Theme::NoteColouring::single, setupName);

            expect (colouring ("Rainbow") == Theme::NoteColouring::rainbow);
            expect (colouring ("Pastel") == Theme::NoteColouring::rainbow);
            expect (colouring ("By note") == Theme::NoteColouring::pitchClass);
            expect (colouring ("By velocity") == Theme::NoteColouring::velocity);
        }

        beginTest ("colour setups: dark backgrounds, bloom in range, exact JSON round trip");
        {
            for (const auto& setupName : expected)
            {
                const auto* s = find (setupName);

                if (s == nullptr)
                    continue;

                const auto& t = s->theme;
                expect (juce::jmax (t.backgroundTop.r, t.backgroundTop.g, t.backgroundTop.b) < 0.2f, setupName);
                expect (t.bloomThreshold >= 0.3f && t.bloomThreshold <= 0.7f, setupName);
                expect (t.bloomIntensity > 0.0f && t.bloomIntensity <= 1.3f, setupName);

                Setup back;
                expect (Setup::fromJson (s->toJson(), back).wasOk(), setupName);
                expect (back == *s, setupName + " round-trips");
            }
        }
    }
};

static ColourSetupTests colourSetupTests;
} // namespace glitter::render
