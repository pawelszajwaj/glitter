#include "render/ColourHistory.h"
#include "render/DustField.h"
#include "render/DustHaze.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <memory>

namespace glitter::render
{
/** V-019: wisps, trails, haze and colour lag for the dust layer. */
class DustLookTests final : public juce::UnitTest
{
public:
    DustLookTests() : juce::UnitTest ("DustLook", "Glitter") {}

    void runTest() override
    {
        testColourHistory();
        testTrails();
        testWisps();
        testHaze();
    }

private:
    static float dist (float ax, float ay, float bx, float by)
    {
        return std::sqrt ((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
    }

    void testColourHistory()
    {
        const Rgba red { 1.0f, 0.0f, 0.0f, 1.0f }, blue { 0.0f, 0.0f, 1.0f, 1.0f },
                   grey { 0.5f, 0.5f, 0.5f, 1.0f };

        beginTest ("colour history: empty returns the fallback");
        {
            ColourHistory h;
            expect (h.at (3.0, grey) == grey);
        }

        beginTest ("colour history: the colour from `lag` seconds ago, blended between samples");
        {
            ColourHistory h;

            // Red for 5 s, then blue; pushed every frame at 60 fps.
            for (int f = 0; f <= 600; ++f)
                h.push (f / 60.0, f < 300 ? red : blue);

            expect (h.at (10.0, grey) == blue);                     // now
            expect (h.at (10.0 - 3.0, grey) == blue);               // 3 s ago: blue already
            expect (h.at (10.0 - 6.0, grey) == red);                // 6 s ago: still red
            bool blended = false;                                   // between the last red and first blue sample

            for (double t = 4.8; t < 5.1; t += 0.005)
            {
                const auto mid = h.at (t, grey);
                blended = blended || (mid.r > 0.05f && mid.r < 0.95f && std::abs (mid.r + mid.b - 1.0f) < 1.0e-5f);
            }

            expect (blended);
            expect (h.at (-100.0, grey) == red);                    // before the oldest: the oldest
            expect (h.at (100.0, grey) == blue);                    // after the newest: the newest
        }

        beginTest ("colour history: fixed size, keeps ~25 s, frames closer than a step are skipped");
        {
            ColourHistory h;

            for (int f = 0; f < 60 * 60; ++f)   // a minute
                h.push (f / 60.0, f < 60 * 30 ? red : blue);

            expectEquals (h.size(), ColourHistory::capacity);
            expect (ColourHistory::span() >= 20.0);   // colourLag's maximum fits
            expect (h.at (60.0 - 20.0, grey) == blue);
            expect (h.at (0.0, grey) == blue);         // red is older than the history: oldest kept is blue
        }

        beginTest ("colour history: time going backwards starts again");
        {
            ColourHistory h;
            h.push (50.0, red);
            h.push (51.0, red);
            h.push (1.0, blue);
            expectEquals (h.size(), 1);
            expect (h.at (0.0, grey) == blue);
        }
    }

    void testTrails()
    {
        constexpr float top = -1.0e6f;

        beginTest ("trail 0: the tail sits on the grain");
        {
            auto field = std::make_unique<DustField>();
            DustMote m;
            m.y = 900.0f;
            m.life = 10.0f;
            field->spawn (m);
            DustField::Motion motion;
            run (*field, 3.0f, motion, top);
            const auto& g = (*field)[0];
            expectEquals (g.tail1x, g.x);
            expectEquals (g.tail2y, g.y);
        }

        beginTest ("trail length is bounded by 2 x speed x trail, and reaches it at a steady speed");
        {
            auto field = std::make_unique<DustField>();
            DustField::Motion motion;
            motion.curl = 0.0f;
            motion.sway = 0.0f;
            motion.rise = 100.0f;

            for (const float trail : { 0.02f, 0.1f, 0.3f })
            {
                field->clear();
                DustMote m;
                m.y = 5000.0f;
                m.life = 20.0f;
                m.trail = trail;
                field->spawn (m);

                // After the rise has eased in, the grain moves at exactly 100 px/s.
                float longest = 0.0f;

                for (int f = 0; f < 60 * 6; ++f)
                {
                    field->update (1.0f / 60.0f, f / 60.0, motion, top);
                    const auto& g = (*field)[0];
                    longest = juce::jmax (longest, dist (g.x, g.y, g.tail2x, g.tail2y));
                }

                const auto& g = (*field)[0];
                const float bound = 2.0f * motion.rise * trail;
                expectLessThan (longest, bound + 0.5f);
                expectWithinAbsoluteError (dist (g.x, g.y, g.tail2x, g.tail2y), bound, 0.05f * bound + 0.5f);
                expectWithinAbsoluteError (dist (g.x, g.y, g.tail1x, g.tail1y), 0.5f * bound, 0.05f * bound + 0.5f);
            }
        }

        beginTest ("spawn puts the tail on the grain (no streak from the origin)");
        {
            auto field = std::make_unique<DustField>();
            DustMote m;
            m.x = 400.0f;
            m.y = 300.0f;
            m.trail = 0.2f;
            m.tail1x = m.tail2x = m.tail1y = m.tail2y = 0.0f;
            field->spawn (m);
            expectEquals ((*field)[0].tail2x, 400.0f);
            expectEquals ((*field)[0].tail2y, 300.0f);
        }
    }

    void testWisps()
    {
        constexpr float top = -1.0e6f;

        beginTest ("headingAt bends for a while, then holds, within limits");
        {
            expectEquals (DustField::headingAt (0.2f, 0.0f, 3.0f), 0.2f);
            expectWithinAbsoluteError (DustField::headingAt (0.0f, 0.3f, 1.0f), 0.3f, 1.0e-6f);
            expectWithinAbsoluteError (DustField::headingAt (0.0f, 0.3f, 10.0f), 0.3f * DustField::bendSeconds, 1.0e-6f);
            expectEquals (DustField::headingAt (1.0f, 0.9f, 10.0f), DustField::maxHeading);
            expectEquals (DustField::headingAt (-1.0f, -0.9f, 10.0f), -DustField::maxHeading);
        }

        beginTest ("default heading: rises straight up, exactly as before");
        {
            auto a = std::make_unique<DustField>();
            DustMote m;
            m.x = 500.0f;
            m.y = 900.0f;
            m.life = 5.0f;
            a->spawn (m);
            DustField::Motion motion;
            motion.curl = 0.0f;
            motion.sway = 0.0f;
            run (*a, 2.0f, motion, top);
            expectEquals ((*a)[0].x, 500.0f);
            expectLessThan ((*a)[0].y, 900.0f - 50.0f);
        }

        beginTest ("a wisp leans and bends: grains with the same path at different speeds string out along it");
        {
            auto field = std::make_unique<DustField>();
            DustField::Motion motion;
            motion.curl = 0.0f;
            motion.sway = 0.0f;
            motion.rise = 60.0f;

            for (int i = 0; i < 5; ++i)
            {
                DustMote m;
                m.x = 500.0f;
                m.y = 900.0f;
                m.life = 10.0f;
                m.heading = 0.3f;     // leaning right
                m.bend = 0.2f;        // and bending further right
                m.speed = 0.7f + 0.15f * (float) i;
                field->spawn (m);
            }

            run (*field, 3.0f, motion, top);

            // All moved up and to the right; faster ones further along: a strand, not a blob.
            for (int i = 0; i < field->size(); ++i)
            {
                expectGreaterThan ((*field)[i].x, 500.0f);
                expectLessThan ((*field)[i].y, 900.0f);
            }

            const auto& slow = (*field)[0];
            const auto& fast = (*field)[4];
            expectGreaterThan (dist (slow.x, slow.y, fast.x, fast.y), 60.0f);
            // ...and the strand points along the (bent) path, not across it.
            const float angle = std::atan2 (fast.x - slow.x, slow.y - fast.y);
            expectGreaterThan (angle, 0.3f);
            expectLessThan (angle, 0.3f + 0.2f * DustField::bendSeconds + 0.05f);
        }
    }

    void testHaze()
    {
        beginTest ("haze: glows where grains gather, eases in and out, ignores outside");
        {
            auto haze = std::make_unique<DustHaze>();
            const float w = 1920.0f, h = 1080.0f;
            const float cw = w / DustHaze::columns, ch = h / DustHaze::rows;

            for (int f = 0; f < 120; ++f)
            {
                haze->begin (0.0f, 0.0f, w, h);

                for (int i = 0; i < 40; ++i)
                    haze->add (cw * 3.5f, ch * 2.5f, 1.0f, 0.2f, 1.0f, 0.4f);   // a dense spot in cell (3, 2)

                haze->add (cw * 10.5f, ch * 5.5f, 1.0f, 1.0f, 1.0f, 1.0f);       // one stray grain
                haze->add (-50.0f, 10.0f, 1.0f, 1.0f, 1.0f, 1.0f);              // outside
                haze->add (10.0f, h + 50.0f, 1.0f, 1.0f, 1.0f, 1.0f);           // outside
                haze->finish (1.0f / 60.0f);

                if (f == 0)
                    expectLessThan (haze->glowAt (3, 2), 0.1f);   // eases in, no pop
            }

            expectGreaterThan (haze->glowAt (3, 2), 0.85f);
            expectLessThan (haze->glowAt (10, 5), 0.15f);
            expectEquals (haze->glowAt (0, 0), 0.0f);
            expectEquals (haze->glowAt (DustHaze::columns - 1, DustHaze::rows - 1), 0.0f);
            const auto c = haze->colourAt (3, 2);
            expectWithinAbsoluteError (c.g, 1.0f, 0.01f);
            expectWithinAbsoluteError (c.r, 0.2f, 0.01f);

            // Dust gone: the glow fades over a second or two, not at once.
            haze->begin (0.0f, 0.0f, w, h);
            haze->finish (1.0f / 60.0f);
            expectGreaterThan (haze->glowAt (3, 2), 0.8f);

            for (int f = 0; f < 60 * 6; ++f)
            {
                haze->begin (0.0f, 0.0f, w, h);
                haze->finish (1.0f / 60.0f);
            }

            expectLessThan (haze->glowAt (3, 2), 0.01f);
        }
    }

    double now = 0.0;

    void run (DustField& field, float seconds, const DustField::Motion& motion, float top)
    {
        for (float done = 0.0f; done < seconds - 1.0e-4f; done += 1.0f / 60.0f)
        {
            field.update (1.0f / 60.0f, now, motion, top);
            now += 1.0 / 60.0;
        }
    }
};

static DustLookTests dustLookTests;
} // namespace glitter::render
