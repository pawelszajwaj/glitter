#include "render/BoltPath.h"
#include "render/BuiltInSetups.h"
#include "render/ElementParticles.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <memory>

namespace glitter::render
{
class ElementTests final : public juce::UnitTest
{
public:
    ElementTests() : juce::UnitTest ("Elements (V-003)", "Glitter") {}

    void runTest() override
    {
        testBolt();
        testWind();
        testParticles();
        testSetups();
    }

private:
    static bool near (float a, float b, float tolerance = 1.0e-3f) { return std::abs (a - b) <= tolerance; }

    void testBolt()
    {
        beginTest ("bolt: main channel runs exactly from start to end, unbroken");
        {
            BoltPath bolt;
            bolt.generate (100.0f, -10.0f, 400.0f, 900.0f, 7, 0.55f, 2);

            expectEquals (bolt.size(), BoltPath::mainSegments + 2 * BoltPath::forkSegments);
            expect (bolt[0].x0 == 100.0f && bolt[0].y0 == -10.0f);
            expect (bolt[BoltPath::mainSegments - 1].x1 == 400.0f && bolt[BoltPath::mainSegments - 1].y1 == 900.0f);

            for (int i = 1; i < BoltPath::mainSegments; ++i)
                expect (bolt[i].x0 == bolt[i - 1].x1 && bolt[i].y0 == bolt[i - 1].y1, "gap in the main channel");

            for (int i = 0; i < bolt.size(); ++i)
                expect (bolt[i].width > 0.0f && bolt[i].width <= 1.0f);
        }

        beginTest ("bolt: kinks stay within the roughness; same seed, same bolt");
        {
            BoltPath a, b, c, straight;
            a.generate (0.0f, 0.0f, 0.0f, 1000.0f, 42, 0.5f, 3);
            b.generate (0.0f, 0.0f, 0.0f, 1000.0f, 42, 0.5f, 3);
            c.generate (0.0f, 0.0f, 0.0f, 1000.0f, 43, 0.5f, 3);
            straight.generate (0.0f, 0.0f, 0.0f, 1000.0f, 42, 0.0f, 0);

            bool same = a.size() == b.size(), different = false;

            for (int i = 0; i < a.size() && same; ++i)
            {
                same = a[i].x0 == b[i].x0 && a[i].y1 == b[i].y1;
                different = different || a[i].x1 != c[i].x1;
            }

            expect (same, "same seed gave a different bolt");
            expect (different, "different seeds gave the same bolt");

            // Each halving level moves a midpoint by at most roughness/2 of its piece; the sum is
            // bounded well below the bolt's length.
            for (int i = 0; i < BoltPath::mainSegments; ++i)
                expect (std::abs (a[i].x1) < 0.5f * 1000.0f, "kink far too wide");

            expectEquals (straight.size(), BoltPath::mainSegments);

            for (int i = 0; i < straight.size(); ++i)
                expect (near (straight[i].x0, 0.0f) && straight[i].y1 > straight[i].y0, "roughness 0 is a straight line");
        }

        beginTest ("bolt: forks start on the main channel; fork count is clamped");
        {
            BoltPath bolt;
            bolt.generate (50.0f, 0.0f, 80.0f, 600.0f, 99, 0.6f, 99);
            expectEquals (bolt.size(), BoltPath::maxSegments);

            for (int f = 0; f < BoltPath::maxForks; ++f)
            {
                const auto& first = bolt[BoltPath::mainSegments + f * BoltPath::forkSegments];
                bool onMain = false;

                for (int i = 0; i < BoltPath::mainSegments; ++i)
                    onMain = onMain || (bolt[i].x0 == first.x0 && bolt[i].y0 == first.y0);

                expect (onMain, "fork doesn't leave from a point of the main channel");
                expect (first.width < 1.0f, "forks are thinner than the channel");
            }
        }
    }

    void testWind()
    {
        beginTest ("wind: steady when variation is 0, follows the sign of the strength");
        {
            WindField steady { 120.0f, 0.0f, 90.0f };
            expectEquals (steady.velocityAt (0.0f, 0.0f, 0.0), 120.0f);
            expectEquals (steady.velocityAt (500.0f, 300.0f, 77.7), 120.0f);

            WindField gusty { -200.0f, 1.0f, 90.0f };

            for (int i = 0; i < 200; ++i)
            {
                const auto w = gusty.velocityAt (0.0f, (float) i * 13.0f, i * 0.37);
                expect (w < 0.0f && w > -400.0f, "gusts vary the speed, never reverse it");
            }

            expectEquals (WindField {}.velocityAt (1.0f, 2.0f, 3.0), 0.0f);
        }
    }

    void testParticles()
    {
        beginTest ("element particles: pool is fixed; dead particles are removed");
        {
            auto pool = std::make_unique<ElementParticles>();   // big: keep it off the stack
            auto& ps = *pool;
            ElementParticle p;
            p.life = 1.0f;

            for (int i = 0; i < ElementParticles::capacity; ++i)
                expect (ps.spawn (p));

            expect (! ps.spawn (p), "spawn past capacity must fail, not allocate");
            ps.update (1.5f, 1.5, 100.0f, 1.0f, {});
            expectEquals (ps.size(), 0);
        }

        beginTest ("element particles: path doesn't depend on frame rate (steady wind, gravity, drag)");
        {
            const WindField wind { 150.0f, 0.0f, 90.0f };
            ElementParticle p;
            p.vx = -80.0f;
            p.vy = -400.0f;
            p.life = 10.0f;
            p.gravityScale = 0.5f;
            p.spin = 2.0f;

            auto onePool = std::make_unique<ElementParticles>(), manyPool = std::make_unique<ElementParticles>();
            auto& one = *onePool;
            auto& many = *manyPool;
            one.spawn (p);
            many.spawn (p);
            one.update (1.2f, 1.2, 430.0f, 1.5f, wind);

            for (int i = 0; i < 144; ++i)
                many.update (1.2f / 144.0f, (i + 1) * (1.2 / 144.0), 430.0f, 1.5f, wind);

            expect (near (one[0].x, many[0].x, 0.05f) && near (one[0].y, many[0].y, 0.05f),
                    "position differs: " + juce::String (one[0].x) + "," + juce::String (one[0].y) + " vs "
                        + juce::String (many[0].x) + "," + juce::String (many[0].y));
            expect (near (one[0].vx, many[0].vx, 0.05f) && near (one[0].vy, many[0].vy, 0.05f));
            expect (near (one[0].angle, 2.4f), "spin turns the sprite");
        }

        beginTest ("element particles: drag carries them with the wind; windScale 0 ignores it");
        {
            const WindField wind { 200.0f, 0.0f, 90.0f };
            ElementParticle carried, still;
            carried.life = still.life = 100.0f;
            carried.gravityScale = still.gravityScale = 0.0f;
            still.windScale = 0.0f;

            auto pool = std::make_unique<ElementParticles>();
            auto& ps = *pool;
            ps.spawn (carried);
            ps.spawn (still);
            ps.update (5.0f, 5.0, 0.0f, 2.0f, wind);

            expect (near (ps[0].vx, 200.0f, 1.0f), "settles at the wind speed");
            expect (near (ps[1].vx, 0.0f) && near (ps[1].x, 0.0f), "not carried");
        }
    }

    void testSetups()
    {
        beginTest ("element setups are built in, in the 200s, each with its own element layers");
        {
            const auto all = BuiltInSetups::getAll();
            const juce::StringArray elements { "Fire", "Blue Flame", "Water", "Earth", "Air", "Ice", "Lightning" };
            int previous = -1;

            for (const auto& element : elements)
            {
                int index = -1;

                for (size_t i = 0; i < all.size(); ++i)
                    if (all[i].name == element)
                        index = (int) i;

                expect (index > 0, element + " missing");

                if (index <= 0)
                    continue;

                expect (index > previous, element + " out of order");
                previous = index;

                const auto& s = all[static_cast<size_t> (index)];
                expect (s.description.isNotEmpty());
                expect (s.theme.name == element, "theme named after the setup");

                juce::StringArray types;

                for (const auto& l : s.layers)
                    types.add (l.type);

                expect (types == juce::StringArray { "elementSky", "elementTrails", "elementStrike", "elementSparks" },
                        element + " layers: " + types.joinIntoString (", "));
            }
        }
    }
};

static ElementTests elementTests;
} // namespace glitter::render
