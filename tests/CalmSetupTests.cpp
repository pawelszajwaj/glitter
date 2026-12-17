#include "render/BuiltInSetups.h"

namespace glitter::render
{
/** V-017: Night Prelude is built in, in the calm 500s, parsed as written, and survives JSON. */
class CalmSetupTests final : public juce::UnitTest
{
public:
    CalmSetupTests() : juce::UnitTest ("Calm setups", "Glitter") {}

    void runTest() override
    {
        beginTest ("Night Prelude: built in, layers and theme as written");
        {
            const auto all = BuiltInSetups::getAll();
            const Setup* s = nullptr;

            for (const auto& candidate : all)
                if (candidate.name == "Night Prelude")
                    s = &candidate;

            expect (s != nullptr, "Night Prelude is built in");

            if (s == nullptr)
                return;

            expect (s->description.isNotEmpty());
            expect (s->theme.colouring == Theme::NoteColouring::drift);
            expect (s->theme.backgroundTop == s->theme.backgroundBottom);
            expectWithinAbsoluteError (s->noteSpeed, 285.0f, 0.001f);
            expect (s->bloom);
            expectWithinAbsoluteError (s->bloomCompression, 1.0f, 0.001f);

            juce::StringArray types;
            for (const auto& l : s->layers)
                types.add (l.type);

            expect (types == juce::StringArray { "background", "glassNotes", "dust", "keyboard" }, types.joinIntoString (", "));
            expect (s->layers[1].params.contains ("fill"), "layer params are read");

            // V-018: notes stay bright to the top, end at the finger release, uniform pills.
            const auto& glass = s->layers[1].params;
            expect ((bool) glass["noFade"], "noFade on");
            expectEquals (glass["pedal"].toString(), juce::String ("off"));
            expectWithinAbsoluteError ((float) glass["velocitySize"], 0.0f, 0.001f);
            expect ((float) glass["velocityBrightness"] <= 0.3f, "velocity barely changes brightness");

            Setup back;
            expect (Setup::fromJson (s->toJson(), back).wasOk());
            expect (back == *s, "round-trips");
        }
    }
};

static CalmSetupTests calmSetupTests;
} // namespace glitter::render
