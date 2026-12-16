#include "render/DynamicsFollower.h"
#include "render/Setup.h"

namespace glitter::render
{
/** V-013: DynamicsFollower (smoothed loudness + pedal) and the Setup field `bloomReact`. */
class DynamicsFollowerTests final : public juce::UnitTest
{
public:
    DynamicsFollowerTests() : juce::UnitTest ("Dynamics follower", "Glitter") {}

    void runTest() override
    {
        testSilence();
        testLoudVersusQuiet();
        testSmoothRiseAndFall();
        testPedal();
        testSetupField();
    }

private:
    static constexpr double frame = 1.0 / 60.0;

    /** Plays `notesPerSecond` strikes at `velocity` for `seconds`, at 60 fps. */
    static void play (DynamicsFollower& f, double seconds, float notesPerSecond, float velocity,
                      float sounding = 0.0f, bool pedal = false)
    {
        double owed = 0.0;
        const int frames = (int) (seconds / frame);

        for (int i = 0; i < frames; ++i)
        {
            owed += notesPerSecond * frame;
            float struck = 0.0f;

            while (owed >= 1.0)
            {
                owed -= 1.0;
                struck += velocity;
            }

            f.update (frame, struck, sounding, pedal);
        }
    }

    void testSilence()
    {
        beginTest ("silence stays at 0");
        DynamicsFollower f;
        play (f, 3.0, 0.0f, 0.0f);
        expectEquals (f.getLoudness(), 0.0f);
        expectEquals (f.getPedal(), 0.0f);
    }

    void testLoudVersusQuiet()
    {
        beginTest ("dense loud playing is loud, sparse soft playing is quiet");
        DynamicsFollower quiet, loud;
        play (quiet, 4.0, 1.0f, 0.3f);
        play (loud, 4.0, 10.0f, 0.9f, 4.0f);

        expectLessThan (quiet.getLoudness(), 0.15f, "one soft note a second");
        expectGreaterThan (loud.getLoudness(), 0.8f, "ten loud notes a second");
        expectLessOrEqual (loud.getLoudness(), 1.0f);
    }

    void testSmoothRiseAndFall()
    {
        beginTest ("rises within ~1 s, falls over ~1–2 s, never jumps");
        DynamicsFollower f;
        float previous = 0.0f, biggestStep = 0.0f;
        float afterHalf = 0.0f, afterOne = 0.0f;

        for (int i = 0; i < 120; ++i)   // 2 s of loud playing: a 0.9 strike every 6th frame (10/s)
        {
            f.update (frame, i % 6 == 0 ? 0.9f : 0.0f, 0.0f, false);
            biggestStep = juce::jmax (biggestStep, std::abs (f.getLoudness() - previous));
            previous = f.getLoudness();

            if (i == 29) afterHalf = f.getLoudness();
            if (i == 59) afterOne = f.getLoudness();
        }

        expectGreaterThan (afterHalf, 0.15f, "already rising after 0.5 s");
        expectGreaterThan (afterOne, 0.5f, "well up after 1 s");
        const float peak = f.getLoudness();

        for (int i = 0; i < 180; ++i)   // 3 s of silence
        {
            f.update (frame, 0.0f, 0.0f, false);
            biggestStep = juce::jmax (biggestStep, std::abs (f.getLoudness() - previous));
            previous = f.getLoudness();

            if (i == 59)
            {
                expectGreaterThan (f.getLoudness(), peak * 0.35f, "still lingering after 1 s");
                expectLessThan (f.getLoudness(), peak * 0.85f, "but clearly falling after 1 s");
            }
        }

        expectLessThan (f.getLoudness(), peak * 0.15f, "mostly gone after 3 s");
        expectLessThan (biggestStep, 0.05f, "no frame-to-frame jump");
    }

    void testPedal()
    {
        beginTest ("pedal eases in and out");
        DynamicsFollower f;
        f.update (frame, 0.0f, 0.0f, true);
        expectGreaterThan (f.getPedal(), 0.0f);
        expectLessThan (f.getPedal(), 0.2f, "no jump on the first frame");
        play (f, 1.0, 0.0f, 0.0f, 0.0f, true);
        expectGreaterThan (f.getPedal(), 0.95f);
        play (f, 1.0, 0.0f, 0.0f, 0.0f, false);
        expectLessThan (f.getPedal(), 0.05f);

        beginTest ("odd input is safe");
        DynamicsFollower g;
        g.update (-1.0, -5.0f, -2.0f, false);
        g.update (10.0, 1000.0f, 500.0f, true);
        expect (g.getLoudness() >= 0.0f && g.getLoudness() <= 1.0f);
        expect (g.getPedal() >= 0.0f && g.getPedal() <= 1.0f);
    }

    void testSetupField()
    {
        beginTest ("Setup bloomReact: default 0, round trip, clamped, applied");
        Setup defaults;
        expectEquals (defaults.bloomReact, 0.0f);

        Setup s;
        s.bloomReact = 0.6f;
        Setup back;
        expect (Setup::fromJson (s.toJson(), back).wasOk());
        expectEquals (back.bloomReact, 0.6f);

        Setup clamped;
        expect (Setup::fromJson (R"({ "bloomReact": 7 })", clamped).wasOk());
        expectEquals (clamped.bloomReact, 1.0f);

        RenderSettings rs;
        s.applyTo (rs);
        expectEquals (rs.bloomReact, 0.6f);
    }
};

static DynamicsFollowerTests dynamicsFollowerTests;
} // namespace glitter::render
