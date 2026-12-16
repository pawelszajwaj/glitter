#include "render/DustField.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <memory>
#include <vector>

namespace glitter::render
{
class DustFieldTests final : public juce::UnitTest
{
public:
    DustFieldTests() : juce::UnitTest ("DustField", "Glitter") {}

    void runTest() override
    {
        DustField::Motion motion;   // rise 50 px/s, curl 1, sway 0.5, scale 1
        constexpr float top = -1.0e6f;

        beginTest ("motes die after their life");
        {
            auto field = std::make_unique<DustField>();
            DustMote m;
            m.life = 2.0f;
            field->spawn (m);
            m.life = 4.0f;
            field->spawn (m);

            step (*field, 1.9f, motion, top);
            expectEquals (field->size(), 2);
            step (*field, 0.2f, motion, top);
            expectEquals (field->size(), 1);
            step (*field, 2.0f, motion, top);
            expectEquals (field->size(), 0);
        }

        beginTest ("pedal: ageRate 1/1.5 makes them linger 1.5x longer");
        {
            auto field = std::make_unique<DustField>();
            DustMote m;
            m.life = 2.0f;
            field->spawn (m);
            auto slow = motion;
            slow.ageRate = 1.0f / 1.5f;
            step (*field, 2.9f, slow, top);
            expectEquals (field->size(), 1);
            step (*field, 0.2f, slow, top);
            expectEquals (field->size(), 0);
        }

        beginTest ("pool is fixed-size: spawns beyond capacity are dropped");
        {
            auto field = std::make_unique<DustField>();
            DustMote m;

            for (int i = 0; i < DustField::capacity; ++i)
                expect (field->spawn (m));

            expect (! field->spawn (m));
            expectEquals (field->size(), DustField::capacity);
            expectWithinAbsoluteError (field->getCrowding(), 1.0f, 1.0e-5f);
            field->clear();
            expectEquals (field->getCrowding(), 0.0f);
        }

        beginTest ("fastSin is close to sin");
        {
            float worst = 0.0f;

            for (float x = -40.0f; x < 40.0f; x += 0.01f)
                worst = juce::jmax (worst, std::abs (DustField::fastSin (x) - std::sin (x)),
                                    std::abs (DustField::fastCos (x) - std::cos (x)));

            expectLessThan (worst, 0.002f);
        }

        beginTest ("motes start almost still and never move fast");
        {
            auto field = std::make_unique<DustField>();
            juce::Random r (42);

            for (int i = 0; i < 200; ++i)
            {
                DustMote m;
                m.x = r.nextFloat() * 1920.0f;
                m.y = 900.0f;
                m.life = 5.0f;
                m.phase = r.nextFloat();
                field->spawn (m);
            }

            // First 0.2 s: barely moved (well under the full rise speed).
            step (*field, 0.2f, motion, top);
            float maxMove = 0.0f;

            for (const auto& m : *field)
                maxMove = juce::jmax (maxMove, std::abs (m.y - 900.0f));

            expectLessThan (maxMove, 2.0f);

            // Afterwards: no frame moves a mote faster than rise + swirl + sway (~85 px/s here).
            std::vector<float> xs ((size_t) field->size()), ys ((size_t) field->size());

            for (int f = 0; f < 240; ++f)
            {

                for (int i = 0; i < field->size(); ++i)
                {
                    xs[(size_t) i] = (*field)[i].x;
                    ys[(size_t) i] = (*field)[i].y;
                }

                const int before = field->size();
                field->update (1.0f / 60.0f, 0.2 + f / 60.0, motion, top);
                expectEquals (field->size(), before);

                for (int i = 0; i < field->size(); ++i)
                {
                    const float dx = (*field)[i].x - xs[(size_t) i], dy = (*field)[i].y - ys[(size_t) i];
                    expectLessThan (std::sqrt (dx * dx + dy * dy) * 60.0f, 90.0f);
                }
            }

            // ...and on the whole they rose.
            float meanY = 0.0f;

            for (const auto& m : *field)
                meanY += m.y / (float) field->size();

            expectLessThan (meanY, 900.0f - 100.0f);
        }

        beginTest ("fade eases in, lingers, reaches zero at the end");
        {
            expectEquals (DustField::fadeAt (0.0f, 3.0f), 0.0f);
            expectGreaterThan (DustField::fadeAt (0.5f, 3.0f), 0.8f);
            expectGreaterThan (DustField::fadeAt (1.5f, 3.0f), DustField::fadeAt (2.5f, 3.0f));
            expectLessThan (DustField::fadeAt (2.95f, 3.0f), 0.01f);
            expectEquals (DustField::fadeAt (3.0f, 3.0f), 0.0f);
            expectEquals (DustField::riseEaseAt (0.0f), 0.0f);
            expectEquals (DustField::riseEaseAt (5.0f), 1.0f);
        }

        beginTest ("motes above the top are removed");
        {
            auto field = std::make_unique<DustField>();
            DustMote m;
            m.y = -5.0f;
            field->spawn (m);
            field->update (0.01f, 0.0, motion, 0.0f);
            expectEquals (field->size(), 0);
        }
    }

private:
    double now = 0.0;

    void step (DustField& field, float seconds, const DustField::Motion& motion, float top)
    {
        for (float done = 0.0f; done < seconds - 1.0e-4f; done += 0.01f)
        {
            field.update (juce::jmin (0.01f, seconds - done), now, motion, top);
            now += 0.01;
        }
    }
};

static DustFieldTests dustFieldTests;
} // namespace glitter::render
