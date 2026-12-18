#include "render/BuiltInSetups.h"

namespace glitter::render
{
/** V-021: the palette setups are built in, load as written and carry their picture's colours. */
class PaletteSetupTests final : public juce::UnitTest
{
public:
    PaletteSetupTests() : juce::UnitTest ("Palette setups", "Glitter") {}

    void runTest() override
    {
        struct Expected
        {
            const char* name;
            const char* light;
            const char* middle;
            const char* dark;
            Colouring colouring;
        };

        const Expected expected[] {
            { "Afterglow",   "F7D37B", "CF386D", "3D1C4F", Colouring::drift },
            { "Far Horizon", "8CEAEF", "2E4AD1", "090D16", Colouring::gradient },
            { "Foxglove",    "CFF367", "D72F92", "04321E", Colouring::hands },
            { "Night Swell", "CBEAFB", "703DC6", "16112B", Colouring::velocity },
            { "Blue Hour",   "ED76AA", "58B2B3", "0C0D1A", Colouring::hands },
        };

        const auto all = BuiltInSetups::getAll();

        for (const auto& e : expected)
        {
            beginTest (e.name);

            const Setup* s = nullptr;
            int withThisName = 0;

            for (const auto& candidate : all)
                if (candidate.name.equalsIgnoreCase (e.name))
                {
                    s = &candidate;
                    ++withThisName;
                }

            expectEquals (withThisName, 1, "built in, under a name of its own");

            if (s == nullptr)
                continue;

            expect (s->description.isNotEmpty());
            expect (s->theme.colouring == e.colouring, "colouring");

            juce::StringArray types;
            for (const auto& l : s->layers)
                types.add (l.type);

            expect (types == juce::StringArray { "background", "glassNotes", "dust", "keyboard" }, types.joinIntoString (", "));

            // The dark colour is the background, the other two are what the notes are drawn in.
            const auto& t = s->theme;
            expect (same (t.backgroundBottom, e.dark) && same (t.keyBed, e.dark), "dark: background and key bed");

            const auto [noteMiddle, noteLight] = noteColours (t);
            expect (same (noteMiddle, e.middle), "middle: one end of the note colours");
            expect (same (noteLight, e.light), "light: the other end");

            const auto dust = paramsOf (*s, "dust"), keyboard = paramsOf (*s, "keyboard");
            const bool drifts = t.colouring == Colouring::drift;
            expect (drifts || (float) dust["colourLag"] == 0.0f, "colourLag reads the drift colour: 0 without drift");
            expect ((keyboard["rimColour"].toString() == "drift") == drifts, "the light line follows the drift only if there is one");

            Setup back;
            expect (Setup::fromJson (s->toJson(), back).wasOk());
            expect (back == *s, "round-trips");
        }
    }

private:
    static bool same (const Rgba& c, const char* hex)
    {
        const auto byte = [] (float v) { return juce::String::toHexString (juce::roundToInt (v * 255.0f)).paddedLeft ('0', 2); };
        return (byte (c.r) + byte (c.g) + byte (c.b)).equalsIgnoreCase (hex);
    }

    /** The two ends of the theme's note colours, as the renderer gets them: middle, light. */
    static std::pair<Rgba, Rgba> noteColours (const Theme& t)
    {
        if (t.colouring == Colouring::drift)
            return { t.getDriftColourAtStep (1.0), t.getDriftColourAtStep (0.0) };

        return { t.getNoteColour (21, 21, 108, 0.0f), t.getNoteColour (108, 21, 108, 1.0f) };
    }

    static juce::NamedValueSet paramsOf (const Setup& s, const juce::String& type)
    {
        for (const auto& l : s.layers)
            if (l.type == type)
                return l.params;

        return {};
    }

    using Colouring = Theme::NoteColouring;
};

static PaletteSetupTests paletteSetupTests;
} // namespace glitter::render
