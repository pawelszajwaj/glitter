#include "render/ParticleSystem.h"

#include <juce_core/juce_core.h>

namespace glitter::render
{
class ParticleSystemTests final : public juce::UnitTest
{
public:
    ParticleSystemTests() : juce::UnitTest ("ParticleSystem", "Glitter") {}

    void runTest() override
    {
        beginTest ("particles die after their life");
        {
            auto psOwner = std::make_unique<ParticleSystem>();  // ~400 KB: keep it off the stack
            auto& ps = *psOwner;
            Particle p;
            p.life = 1.0f;
            ps.spawn (p);
            p.life = 2.0f;
            ps.spawn (p);
            expectEquals (ps.size(), 2);

            ps.update (0.5f, 0.0f, 0.0f);
            expectEquals (ps.size(), 2);
            ps.update (0.6f, 0.0f, 0.0f);
            expectEquals (ps.size(), 1);
            expectEquals (ps[0].life, 2.0f);
            ps.update (1.0f, 0.0f, 0.0f);
            expectEquals (ps.size(), 0);
        }

        beginTest ("pool is fixed-size: spawns beyond capacity are dropped");
        {
            auto psOwner = std::make_unique<ParticleSystem>();  // ~400 KB: keep it off the stack
            auto& ps = *psOwner;
            Particle p;

            for (int i = 0; i < ParticleSystem::capacity; ++i)
                expect (ps.spawn (p));

            expect (! ps.spawn (p));
            expectEquals (ps.size(), ParticleSystem::capacity);
        }

        beginTest ("motion does not depend on how time is split into frames");
        {
            const auto run = [] (int steps, float gravityScale)
            {
                auto psOwner = std::make_unique<ParticleSystem>();  // ~400 KB: keep it off the stack
                auto& ps = *psOwner;
                Particle p;
                p.vx = 120.0f;
                p.vy = -400.0f;
                p.life = 10.0f;
                p.gravityScale = gravityScale;
                ps.spawn (p);

                for (int i = 0; i < steps; ++i)
                    ps.update (0.6f / (float) steps, 430.0f, 2.2f);

                return ps[0];
            };

            for (const float gs : { 1.0f, -0.12f })
            {
                const auto a = run (1, gs), b = run (36, gs), c = run (600, gs);  // e.g. 60, 240+ fps
                expectWithinAbsoluteError (a.x, b.x, 0.01f);
                expectWithinAbsoluteError (a.y, b.y, 0.01f);
                expectWithinAbsoluteError (a.x, c.x, 0.05f);
                expectWithinAbsoluteError (a.y, c.y, 0.05f);
                expectWithinAbsoluteError (a.vy, c.vy, 0.05f);
            }
        }

        beginTest ("gravity pulls sparks back down");
        {
            auto psOwner = std::make_unique<ParticleSystem>();  // ~400 KB: keep it off the stack
            auto& ps = *psOwner;
            Particle p;
            p.vy = -300.0f;
            p.life = 10.0f;
            ps.spawn (p);
            ps.update (3.0f, 430.0f, 2.2f);
            expect (ps[0].vy > 0.0f, "falling after a while");
        }
    }
};

static ParticleSystemTests particleSystemTests;
} // namespace glitter::render
