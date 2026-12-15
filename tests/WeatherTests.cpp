#include "render/BuiltInSetups.h"
#include "render/LightningBolt.h"
#include "render/SnowCover.h"
#include "render/WeatherActivity.h"

#include <juce_core/juce_core.h>

#include <cmath>

namespace glitter::render
{
class WeatherTests final : public juce::UnitTest
{
public:
    WeatherTests() : juce::UnitTest ("Weather (V-004)", "Glitter") {}

    void runTest() override
    {
        testActivity();
        testSnowCover();
        testLightning();
        testSetups();
    }

private:
    void testActivity()
    {
        beginTest ("activity: idle stays 0, strikes raise it, it calms down after");
        {
            WeatherActivity a;

            for (int i = 0; i < 60; ++i)
                a.update (1.0f / 60.0f, 0);

            expectEquals (a.getLevel(), 0.0f);

            for (int i = 0; i < 120; ++i)
            {
                if (i % 15 == 0)
                    a.strike (0.9f);

                a.update (1.0f / 60.0f, 3);
            }

            const float playing = a.getLevel();
            expect (playing > 0.5f, "hard playing gives a high level: " + juce::String (playing));
            expect (playing <= 1.0f);

            for (int i = 0; i < 60 * 20; ++i)
                a.update (1.0f / 60.0f, 0);

            expect (a.getLevel() < 0.05f, "calms down: " + juce::String (a.getLevel()));
        }

        beginTest ("activity: soft playing is lower than hard playing");
        {
            WeatherActivity soft, hard;

            for (int i = 0; i < 120; ++i)
            {
                if (i % 30 == 0)
                {
                    soft.strike (0.2f);
                    hard.strike (1.0f);
                }

                soft.update (1.0f / 60.0f, 1);
                hard.update (1.0f / 60.0f, 1);
            }

            expect (soft.getLevel() < hard.getLevel());
        }

        beginTest ("activity: about the same at 60 and 240 fps");
        {
            WeatherActivity a60, a240;
            a60.strike (1.0f);
            a240.strike (1.0f);

            for (int i = 0; i < 60; ++i)
                a60.update (1.0f / 60.0f, 2);

            for (int i = 0; i < 240; ++i)
                a240.update (1.0f / 240.0f, 2);

            expectWithinAbsoluteError (a60.getLevel(), a240.getLevel(), 0.01f);
        }
    }

    void testSnowCover()
    {
        std::array<float, SnowCover::numNotes> cold {}, warm {};
        warm[60] = 1.0f;

        beginTest ("snow cover: builds up, never beyond 1");
        {
            SnowCover c;
            expectEquals (c.getDepth (60), 0.0f);

            c.update (1.0f, 0.1f, 1.0f, cold);
            expect (c.getDepth (60) > 0.0f);

            for (int i = 0; i < 1000; ++i)
                c.update (1.0f, 0.5f, 1.0f, cold);

            for (int n = 0; n < SnowCover::numNotes; ++n)
                expect (c.getDepth (n) <= 1.0f && c.getDepth (n) > 0.9f);
        }

        beginTest ("snow cover: melts on warm keys only");
        {
            SnowCover c;
            c.fill (0.6f);
            const float before61 = c.getDepth (61);

            for (int i = 0; i < 60; ++i)
                c.update (1.0f / 60.0f, 0.0f, 1.0f, warm);

            expectEquals (c.getDepth (60), 0.0f);
            expectEquals (c.getDepth (61), before61);
        }

        beginTest ("snow cover: a shake removes a fraction and returns it");
        {
            SnowCover c;
            c.fill (0.5f);
            const float before = c.getDepth (40);
            const float removed = c.shake (40, 0.5f);
            expectWithinAbsoluteError (removed, before * 0.5f, 1.0e-6f);
            expectWithinAbsoluteError (c.getDepth (40), before * 0.5f, 1.0e-6f);
            expectEquals (c.shake (-1, 1.0f), 0.0f);
            expectEquals (c.shake (200, 1.0f), 0.0f);
        }

        beginTest ("snow cover: keys differ but stay within 0.6–1.4");
        {
            float lo = 2.0f, hi = 0.0f;

            for (int n = 0; n < SnowCover::numNotes; ++n)
            {
                lo = juce::jmin (lo, SnowCover::getVariation (n));
                hi = juce::jmax (hi, SnowCover::getVariation (n));
            }

            expect (lo >= 0.6f && hi <= 1.4f);
            expect (hi - lo > 0.3f, "visible variation");
        }
    }

    void testLightning()
    {
        beginTest ("lightning: main channel runs from start to the key, connected");
        {
            auto bolt = std::make_unique<LightningBolt>();
            bolt->generate (300.0f, 20.0f, 800.0f, 900.0f, 0.3f, 3, 1234u);

            expectEquals (bolt->getNumMainSegments(), LightningBolt::mainSegments);
            expectEquals (bolt->getNumSegments(), LightningBolt::mainSegments + 3 * LightningBolt::forkSegments);

            const auto& first = bolt->getSegment (0);
            const auto& last = bolt->getSegment (bolt->getNumMainSegments() - 1);
            expectEquals (first.x0, 300.0f);
            expectEquals (first.y0, 20.0f);
            expectEquals (last.x1, 800.0f);
            expectEquals (last.y1, 900.0f);

            for (int i = 1; i < bolt->getNumMainSegments(); ++i)
            {
                expectEquals (bolt->getSegment (i).x0, bolt->getSegment (i - 1).x1);
                expectEquals (bolt->getSegment (i).y0, bolt->getSegment (i - 1).y1);
            }

            for (const auto& seg : *bolt)
            {
                expect (seg.y0 >= 20.0f && seg.y0 <= 900.0f && seg.y1 >= 20.0f && seg.y1 <= 900.0f, "stays between sky and key");
                expect (std::isfinite (seg.x0) && std::isfinite (seg.x1));
                expect (seg.width > 0.0f && seg.bright >= 0.0f && seg.bright <= 1.0f);
            }
        }

        beginTest ("lightning: same seed, same bolt; forks are clamped");
        {
            auto a = std::make_unique<LightningBolt>();
            auto b = std::make_unique<LightningBolt>();
            a->generate (0.0f, 0.0f, 100.0f, 500.0f, 0.4f, 99, 7u);
            b->generate (0.0f, 0.0f, 100.0f, 500.0f, 0.4f, 99, 7u);

            expectEquals (a->getNumSegments(), LightningBolt::maxSegments);

            for (int i = 0; i < a->getNumSegments(); ++i)
                expectEquals (a->getSegment (i).x1, b->getSegment (i).x1);

            b->generate (0.0f, 0.0f, 100.0f, 500.0f, 0.4f, 99, 8u);
            bool differs = false;

            for (int i = 0; i < a->getNumSegments(); ++i)
                differs = differs || a->getSegment (i).x1 != b->getSegment (i).x1;

            expect (differs, "another seed gives another bolt");

            a->generate (0.0f, 0.0f, 100.0f, 500.0f, 0.4f, -3, 7u);
            expectEquals (a->getNumSegments(), LightningBolt::mainSegments);
        }
    }

    void testSetups()
    {
        beginTest ("weather setups: all five built in, in the 300s order after the others, JSON round trip");
        {
            const auto all = BuiltInSetups::getAll();
            const char* const setupNames[] = { "Rain", "Snow", "Thunderstorm", "Fog", "Sunrise" };
            int previous = -1;

            for (const auto* setupName : setupNames)
            {
                int index = -1;

                for (int i = 0; i < (int) all.size(); ++i)
                    if (all[static_cast<size_t> (i)].name == setupName)
                        index = i;

                expect (index >= 0, juce::String ("missing setup ") + setupName);

                if (index < 0)
                    continue;

                expect (index > previous, "weather setups in their order");
                previous = index;

                const auto& s = all[static_cast<size_t> (index)];
                expect (s.description.isNotEmpty());
                expect (s.layers.size() >= 4);
                expectEquals (s.layers.front().type, juce::String ("sky"));

                Setup back;
                expect (Setup::fromJson (s.toJson(), back).wasOk());
                expect (back == s, juce::String ("round trip: ") + setupName);
            }
        }
    }
};

static WeatherTests weatherTests;
} // namespace glitter::render
