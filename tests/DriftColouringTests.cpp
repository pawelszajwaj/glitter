#include "render/DriftClock.h"
#include "render/Setup.h"
#include "render/Theme.h"

#include <cmath>
#include <vector>

namespace glitter::render
{
/** V-009 drift colouring (Theme::getDriftColour*, DriftClock) and the V-008 bloom fields
    of Setup / RenderSettings. */
class DriftColouringTests final : public juce::UnitTest
{
public:
    DriftColouringTests() : juce::UnitTest ("Drift colouring and soft bloom", "Glitter") {}

    void runTest() override
    {
        testColourAtTime();
        testWheel();
        testJson();
        testClock();
        testBloomFields();
    }

private:
    static Theme threeStops()
    {
        auto t = Theme::midnight();
        t.colouring = Theme::NoteColouring::drift;
        t.palette = { { { 0.42f, 0.39f, 1.00f, 1.0f },     // violet-blue
                        { 0.42f, 1.00f, 0.54f, 1.0f },     // green
                        { 1.00f, 0.80f, 0.29f, 1.0f },     // gold
                        { 1.00f, 0.00f, 0.00f, 1.0f } } }; // not used with 3 stops
        t.driftStops = 3;
        t.driftSeconds = 10.0f;
        return t;
    }

    static float distance (Rgba a, Rgba b)
    {
        return std::abs (a.r - b.r) + std::abs (a.g - b.g) + std::abs (a.b - b.b) + std::abs (a.a - b.a);
    }

    static float saturationOf (Rgba c)
    {
        const auto mx = juce::jmax (c.r, c.g, c.b);
        return mx <= 0.0f ? 0.0f : (mx - juce::jmin (c.r, c.g, c.b)) / mx;
    }

    void expectSameColour (Rgba a, Rgba b, const juce::String& what)
    {
        expect (distance (a, b) < 1.0e-4f, what + ": " + juce::String (distance (a, b)));
    }

    void testColourAtTime()
    {
        beginTest ("drift: each stop in order, driftSeconds apart, then back to the first");
        {
            const auto t = threeStops();
            expectSameColour (t.getDriftColour (0.0), t.palette[0], "start");
            expectSameColour (t.getDriftColour (10.0), t.palette[1], "one step");
            expectSameColour (t.getDriftColour (20.0), t.palette[2], "two steps");
            expectSameColour (t.getDriftColour (30.0), t.palette[0], "loops (palette[3] unused)");
            expectSameColour (t.getDriftColour (40.0), t.palette[1], "and again");
            expectSameColour (t.getDriftColour (-10.0), t.palette[2], "negative time wraps");
            expectSameColour (t.getDriftColourAtStep (1.0), t.palette[1], "by step");
            expectSameColour (t.getNoteColour (60, 21, 108), t.palette[0], "getNoteColour: the first stop");
            expect (! t.isVelocityDependent());
        }

        beginTest ("drift: eased, not linear: lingers near a stop, fastest mid-way");
        {
            const auto t = threeStops();
            const auto from = t.palette[0], to = t.palette[1];
            const auto total = distance (from, to);

            // 10 % of the way in time is much less than 10 % of the way in colour.
            expect (distance (from, t.getDriftColour (1.0)) < 0.06f * total, "slow start");
            expect (distance (to, t.getDriftColour (9.0)) < 0.06f * total, "slow arrival");

            const auto early = distance (t.getDriftColour (0.0), t.getDriftColour (0.5));
            const auto middle = distance (t.getDriftColour (4.75), t.getDriftColour (5.25));
            expect (middle > 4.0f * early, "faster in the middle");
        }

        beginTest ("drift: smooth (no jumps) and vivid in between");
        {
            const auto t = threeStops();
            auto previous = t.getDriftColour (0.0);
            float largest = 0.0f, leastSaturated = 1.0f;

            for (int i = 1; i <= 3000; ++i)   // the whole 30 s loop at 100 samples a second
            {
                const auto c = t.getDriftColour (i * 0.01);
                largest = juce::jmax (largest, distance (previous, c));
                leastSaturated = juce::jmin (leastSaturated, saturationOf (c));
                previous = c;
            }

            expect (largest < 0.02f, "largest step between 10 ms samples: " + juce::String (largest));
            expect (leastSaturated > 0.55f, "never goes grey: " + juce::String (leastSaturated));
        }

        beginTest ("drift: 2 and 4 stops; a grey stop takes the other's hue");
        {
            auto t = threeStops();
            t.driftStops = 2;
            expectSameColour (t.getDriftColour (20.0), t.palette[0], "2 stops loop after 2 steps");

            t.driftStops = 4;
            expectSameColour (t.getDriftColour (30.0), t.palette[3], "4th stop");
            expectSameColour (t.getDriftColour (40.0), t.palette[0], "loops after 4");

            t.driftStops = 2;
            t.palette[0] = { 0.5f, 0.5f, 0.5f, 1.0f };
            t.palette[1] = { 0.0f, 0.0f, 1.0f, 1.0f };
            const auto mid = t.getDriftColour (5.0);
            expect (mid.b > mid.r && mid.b > mid.g, "grey to blue goes through greyish blue");
        }
    }

    void testWheel()
    {
        beginTest ("drift wheel: full turn at a steady pace, partial span swings back and forth");
        {
            auto t = threeStops();
            t.driftWheel = true;
            t.hueStart = 0.0f;
            t.hueSpan = 1.0f;
            t.hueSaturation = 1.0f;
            t.hueBrightness = 1.0f;
            t.driftSeconds = 100.0f;

            expect (t.getDriftLoopSteps() == 1);
            expectSameColour (t.getDriftColour (0.0), { 1, 0, 0, 1 }, "red at the start");
            expectSameColour (t.getDriftColour (100.0 / 3.0), Theme::fromHsv (1.0f / 3.0f, 1, 1), "green a third in");
            expectSameColour (t.getDriftColour (100.0), { 1, 0, 0, 1 }, "back to red");

            t.hueSpan = 0.5f;
            expect (t.getDriftLoopSteps() == 2);
            expectSameColour (t.getDriftColour (100.0), Theme::fromHsv (0.5f, 1, 1), "end of the span");
            expectSameColour (t.getDriftColour (150.0), t.getDriftColour (50.0), "swings back");
            expectSameColour (t.getDriftColour (200.0), { 1, 0, 0, 1 }, "and returns");
        }
    }

    void testJson()
    {
        beginTest ("drift JSON: round-trips exactly; a short palette sets the stops; clamped");
        {
            auto t = threeStops();
            t.driftWheel = true;
            t.driftSeconds = 45.5f;
            t.driftReact = 0.7f;
            const auto back = Theme::fromVar (juce::JSON::parse (juce::JSON::toString (t.toVar())));
            expect (back == t);

            const auto prelude = Theme::fromVar (juce::JSON::parse (
                R"({ "base": "Midnight", "colouring": "drift", "palette": ["#6B63FF", "#6CFF8A", "#FFCC4A"], "driftSeconds": 45 })"));
            expect (prelude.colouring == Theme::NoteColouring::drift);
            expect (prelude.driftStops == 3);
            expect (prelude.driftSeconds == 45.0f);
            expect (prelude.driftReact == Theme().driftReact, "default react");

            const auto four = Theme::fromVar (juce::JSON::parse (
                R"({ "colouring": "drift", "palette": ["#6B63FF", "#6CFF8A", "#FFCC4A", "#5FF2D8"] })"));
            expect (four.driftStops == 4);

            const auto clamped = Theme::fromVar (juce::JSON::parse (
                R"({ "colouring": "drift", "driftStops": 9, "driftSeconds": 0, "driftReact": 5 })"));
            expect (clamped.driftStops == Theme::maxDriftStops);
            expect (clamped.driftSeconds == Theme::minDriftSeconds);
            expect (clamped.driftReact == 1.0f);

            const auto old = Theme::fromVar (juce::JSON::parse (R"({ "base": "Aurora" })"));
            expect (old == Theme::aurora(), "old files: unchanged");
        }

        beginTest ("drift JSON: a whole setup with drift round-trips");
        {
            Setup s;
            s.name = "Drift test";
            s.theme = threeStops();
            Setup back;
            expect (Setup::fromJson (s.toJson(), back).wasOk());
            expect (back == s);
        }
    }

    void testClock()
    {
        beginTest ("drift clock: steady pace when quiet; react speeds it up a little, smoothly");
        {
            auto t = threeStops();   // 10 s per step, 3 steps
            DriftClock quiet;

            for (int i = 0; i < 600; ++i)
                quiet.advance (t, 1.0 / 60.0, 0.0f);   // 10 s

            expectWithinAbsoluteError (quiet.getStep(), 1.0, 1.0e-6);
            expect (quiet.getLoudness() == 0.0f);
            expectSameColour (quiet.getColour (t), t.palette[1], "the clock's colour");

            for (int i = 0; i < 1200; ++i)
                quiet.advance (t, 1.0 / 60.0, 0.0f);   // 20 s more: wraps within the loop

            expect (quiet.getStep() >= 0.0 && quiet.getStep() < 3.0);
            const auto offLoop = std::abs (std::remainder (quiet.getStep(), 3.0));   // 2.9999999 is the start too
            expect (offLoop < 1.0e-6, "one loop later, the start again: " + juce::String (quiet.getStep(), 9));

            // Loud playing: 15 strikes a second at velocity 0.9.
            const auto loudRun = [] (const Theme& theme, std::vector<float>* speeds)
            {
                DriftClock c;
                for (int i = 0; i < 600; ++i)
                {
                    c.advance (theme, 1.0 / 60.0, (i % 4 == 0) ? 0.9f : 0.0f);
                    if (speeds != nullptr)
                        speeds->push_back (c.getSpeed (theme));
                }
                return c.getStep();
            };

            t.driftReact = 0.0f;
            expectWithinAbsoluteError (loudRun (t, nullptr), 1.0, 1.0e-6, "react 0: loudness ignored");

            t.driftReact = 1.0f;
            std::vector<float> speeds;
            const auto loudStep = loudRun (t, &speeds);
            expect (loudStep > 1.3, "react 1: faster when loud");
            expect (loudStep < 1.0 + DriftClock::maxReactBoost, "but bounded");

            float largestChange = 0.0f;
            for (size_t i = 1; i < speeds.size(); ++i)
                largestChange = juce::jmax (largestChange, std::abs (speeds[i] - speeds[i - 1]));

            expect (largestChange < 0.25f, "speed changes gradually: " + juce::String (largestChange));
        }
    }

    void testBloomFields()
    {
        beginTest ("soft bloom (V-008): defaults keep the old look; JSON round-trips and clamps");
        {
            const RenderSettings defaults;
            expect (defaults.bloomRadius == 1.0f && defaults.bloomCompression == 0.0f);

            Setup old;
            expect (Setup::fromJson (R"({ "name": "Old", "bloomAmount": 1.2 })", old).wasOk());
            expect (old.bloomRadius == 1.0f && old.bloomCompression == 0.0f, "old files: unchanged");

            Setup s;
            s.name = "Soft";
            s.bloomRadius = 0.35f;
            s.bloomCompression = 0.8f;
            Setup back;
            expect (Setup::fromJson (s.toJson(), back).wasOk());
            expect (back == s);

            RenderSettings rs;
            back.applyTo (rs);
            expect (rs.bloomRadius == 0.35f && rs.bloomCompression == 0.8f, "applied to the settings");

            Setup clamped;
            expect (Setup::fromJson (R"({ "bloomRadius": 9, "bloomCompression": -1 })", clamped).wasOk());
            expect (clamped.bloomRadius == RenderSettings::maxBloomRadius && clamped.bloomCompression == 0.0f);
        }
    }
};

static DriftColouringTests driftColouringTests;
} // namespace glitter::render
