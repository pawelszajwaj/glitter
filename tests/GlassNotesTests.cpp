// V-010: glass notes, the logic parts (pill shape over time, colour kept per strike).

#include "render/GlassNoteShape.h"
#include "render/StrikeColours.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <cstdint>
#include <memory>

namespace glitter::render
{
class GlassNotesTests final : public juce::UnitTest
{
public:
    GlassNotesTests() : juce::UnitTest ("GlassNotes", "Glitter") {}

    void runTest() override
    {
        using PedalDisplay = RenderSettings::PedalDisplay;

        const Rgba red { 1.0f, 0.0f, 0.0f, 1.0f }, green { 0.0f, 1.0f, 0.0f, 1.0f },
                   blue { 0.0f, 0.0f, 1.0f, 1.0f }, grey { 0.5f, 0.5f, 0.5f, 1.0f };

        beginTest ("StrikeColours: each strike keeps its own colour");
        {
            auto colours = std::make_unique<StrikeColours>();
            colours->record (60, 1.0, red);
            colours->record (60, 2.0, green);
            colours->record (61, 2.0, blue);

            expect (colours->find (60, 1.0, grey) == red);
            expect (colours->find (60, 2.0, grey) == green);
            expect (colours->find (61, 2.0, grey) == blue);
            expect (colours->find (60, 3.0, grey) == grey, "unknown strike: fallback");
            expect (colours->find (200, 1.0, grey) == grey, "out of range: fallback");
        }

        beginTest ("StrikeColours: only the last perNote strikes are kept");
        {
            auto colours = std::make_unique<StrikeColours>();

            for (int i = 0; i <= StrikeColours::perNote; ++i)
                colours->record (40, (double) i, i == 0 ? red : green);

            expect (colours->find (40, 0.0, grey) == grey, "the oldest was overwritten");
            expect (colours->find (40, 1.0, grey) == green);
            expect (colours->find (40, (double) StrikeColours::perNote, grey) == green);
        }

        beginTest ("re-striking a key keeps the older note's colour (drift)");
        {
            // As the layer does it: record noteColours[note] at each new press, find by trail.start.
            KeyboardState kb;
            auto tracker = std::make_unique<NoteTrailTracker>();
            auto colours = std::make_unique<StrikeColours>();
            std::uint32_t seen = 0;

            const auto frame = [&] (Rgba currentColour)
            {
                const auto& key = kb.getKey (64);

                if (key.pressCount != seen)
                {
                    seen = key.pressCount;
                    colours->record (64, key.pressTime, currentColour);
                }

                tracker->update (kb, 21, 108);
            };

            kb.apply (NoteEvent::noteOn (64, 0.7f, 1.0));
            frame (red);
            kb.apply (NoteEvent::noteOff (64, 1.4));
            frame (red);
            kb.apply (NoteEvent::noteOn (64, 0.7f, 2.0));
            frame (blue);   // the drift has moved on; noteColours[64] is now blue

            expectEquals (tracker->size(), 2);
            expect (colours->find (64, (*tracker)[0].start, blue) == red, "old note stays red");
            expect (colours->find (64, (*tracker)[1].start, red) == blue, "new note is blue");
        }

        GlassNoteShape::Params params;   // width 0.7, grow 0.08 s, fade 1.2 s, pedal held
        GlassNoteShape::Geometry g;
        g.keyTop = 800.0f;
        g.pixelsPerSecond = 100.0f;
        g.keyWidth = 40.0f;

        NoteTrail held;
        held.note = 60;
        held.start = 10.0;
        held.velocity = 1.0f;

        beginTest ("grow-in: smoothstep from nothing over growTime");
        {
            g.now = 10.0;
            expect (! GlassNoteShape::compute (held, params, g).visible, "invisible at the strike");

            g.now = 10.04;   // half way: smoothstep (0.5) = 0.5
            const auto half = GlassNoteShape::compute (held, params, g);
            expect (half.visible);
            expectWithinAbsoluteError (half.brightness, 0.5f, 1.0e-4f);
            expectWithinAbsoluteError (half.width, 40.0f * 0.7f * 1.15f * 0.65f, 1.0e-3f);

            g.now = 10.08;
            const auto full = GlassNoteShape::compute (held, params, g);
            expectWithinAbsoluteError (full.brightness, 1.0f, 1.0e-4f);
            expectWithinAbsoluteError (full.width, 40.0f * 0.7f * 1.15f, 1.0e-3f);
        }

        beginTest ("velocity: width +-15 %, brightness, never below a floor");
        {
            g.now = 11.0;
            auto soft = held;
            soft.velocity = 0.0f;
            const auto loud = GlassNoteShape::compute (held, params, g);
            const auto quiet = GlassNoteShape::compute (soft, params, g);
            expectWithinAbsoluteError (loud.width / quiet.width, 1.15f / 0.85f, 1.0e-4f);
            expectWithinAbsoluteError (quiet.brightness, GlassNoteShape::minBrightness, 1.0e-4f);
        }

        beginTest ("a short note is a square pill on the key, a long one a tall capsule");
        {
            g.now = 10.1;   // risen 10 px, narrower than wide
            const auto shortPill = GlassNoteShape::compute (held, params, g);
            expectWithinAbsoluteError (shortPill.bottom, 800.0f, 1.0e-3f);
            expectWithinAbsoluteError (shortPill.bottom - shortPill.top, shortPill.width, 1.0e-3f);

            g.now = 13.0;   // held 3 s: 300 px tall
            const auto longPill = GlassNoteShape::compute (held, params, g);
            expectWithinAbsoluteError (longPill.top, 500.0f, 1.0e-3f);
            expectWithinAbsoluteError (longPill.bottom, 800.0f, 1.0e-3f);
            expectWithinAbsoluteError (longPill.pedalFrom, 800.0f, 1.0e-3f, "no pedal-held part");
        }

        NoteTrail pedalled = held;   // finger lifted at 11, pedal held it until 12
        pedalled.released = true;
        pedalled.release = 11.0;
        pedalled.ended = true;
        pedalled.end = 12.0;

        beginTest ("fade-out: (1 - u)^2 after the note lets go of the key");
        {
            g.now = 12.6;   // u = 0.5
            const auto p = GlassNoteShape::compute (pedalled, params, g);
            expectWithinAbsoluteError (p.brightness, 0.25f, 1.0e-4f);
            expectWithinAbsoluteError (p.bottom, 800.0f - 60.0f, 1.0e-3f);

            g.now = 13.3;
            expect (! GlassNoteShape::compute (pedalled, params, g).visible, "gone after fadeTime");
        }

        beginTest ("pedal: held dims the pedal-held part, lines adds a stem, off lets go at release");
        {
            g.now = 12.5;   // bottom (end) at 750, release at 650, strike at 550

            const auto heldPill = GlassNoteShape::compute (pedalled, params, g);
            expectWithinAbsoluteError (heldPill.top, 550.0f, 1.0e-3f);
            expectWithinAbsoluteError (heldPill.bottom, 750.0f, 1.0e-3f);
            expectWithinAbsoluteError (heldPill.pedalFrom, 650.0f, 1.0e-3f);
            expect (! heldPill.hasStem);

            auto lines = params;
            lines.pedal = PedalDisplay::lines;
            const auto linesPill = GlassNoteShape::compute (pedalled, lines, g);
            expectWithinAbsoluteError (linesPill.bottom, 650.0f, 1.0e-3f);
            expect (linesPill.hasStem);
            expectWithinAbsoluteError (linesPill.stemTop, 650.0f, 1.0e-3f);
            expectWithinAbsoluteError (linesPill.stemBottom, 750.0f, 1.0e-3f);
            expect (linesPill.stemWidth < linesPill.width);

            // Finger lifted at 11, pedal still down at 11.6.
            auto sounding = held;
            sounding.released = true;
            sounding.release = 11.0;
            g.now = 11.6;

            auto off = params;
            off.pedal = PedalDisplay::off;
            const auto offPill = GlassNoteShape::compute (sounding, off, g);
            expectWithinAbsoluteError (offPill.bottom, 740.0f, 1.0e-3f, "let go at the finger release");
            expectWithinAbsoluteError (offPill.brightness, 0.25f, 1.0e-4f, "and fades from there");
            expect (! offPill.hasStem);

            const auto stillHeld = GlassNoteShape::compute (sounding, params, g);
            expectWithinAbsoluteError (stillHeld.bottom, 800.0f, 1.0e-3f, "held: stays on the key");
            expectWithinAbsoluteError (stillHeld.pedalFrom, 740.0f, 1.0e-3f);
            expectWithinAbsoluteError (stillHeld.brightness, 1.0f, 1.0e-4f);
        }

        beginTest ("removeBefore: off the view or faded out, whichever is sooner");
        {
            g.now = 100.0;
            expectWithinAbsoluteError (GlassNoteShape::removeBefore (params, g, 0.0f), 100.0 - 1.2, 1.0e-6);
            auto slow = params;
            slow.fadeTime = 20.0f;
            expectWithinAbsoluteError (GlassNoteShape::removeBefore (slow, g, 0.0f), 100.0 - 8.0, 1.0e-6);
        }

        // V-018 ---------------------------------------------------------------------------------

        beginTest ("V-018 defaults: no new option changes anything");
        {
            const GlassNoteShape::Params defaults;
            expect (! defaults.noFade);
            expectEquals (defaults.velocitySize, 1.0f);
            expectEquals (defaults.velocityBrightness, 1.0f);

            // Amount 1 = velocity as it is.
            for (float v : { 0.0f, 0.3f, 0.77f, 1.0f })
                expectWithinAbsoluteError (GlassNoteShape::effectiveVelocity (v, 1.0f), v, 1.0e-6f);

            // Pedal "app" follows the app setting with the old 60 % dimming.
            for (auto app : { PedalDisplay::off, PedalDisplay::held, PedalDisplay::lines })
            {
                const auto look = GlassNoteShape::resolvePedal (GlassNoteShape::PedalMode::app, app);
                expect (look.display == app);
                expectWithinAbsoluteError (look.dim, 0.6f, 1.0e-6f);
            }
        }

        beginTest ("V-018 noFade: full brightness while rising, removed only off the view");
        {
            auto noFade = params;
            noFade.noFade = true;

            for (double t : { 12.0, 12.6, 13.3, 15.0, 19.0 })
            {
                g.now = t;
                const auto p = GlassNoteShape::compute (pedalled, noFade, g);
                expect (p.visible, "still on screen at " + juce::String (t));
                expectWithinAbsoluteError (p.brightness, 1.0f, 1.0e-4f);
                expectWithinAbsoluteError (p.bottom, 800.0f - (float) (t - 12.0) * 100.0f, 1.0e-2f, "keeps rising");
            }

            g.now = 20.1;   // bottom (end at 12) has risen past the top
            expect (! GlassNoteShape::compute (pedalled, noFade, g).visible, "gone once off the top");

            // The grow-in still eases.
            g.now = 10.04;
            expectWithinAbsoluteError (GlassNoteShape::compute (held, noFade, g).brightness, 0.5f, 1.0e-4f);

            // Pedal off + noFade: lets go at the finger release, no fade either.
            auto sounding = held;
            sounding.released = true;
            sounding.release = 11.0;
            noFade.pedal = PedalDisplay::off;
            g.now = 11.6;
            const auto off = GlassNoteShape::compute (sounding, noFade, g);
            expectWithinAbsoluteError (off.bottom, 740.0f, 1.0e-3f);
            expectWithinAbsoluteError (off.brightness, 1.0f, 1.0e-4f);

            // Removal waits for the note to leave the view (800 px at 100 px/s), not fadeTime.
            noFade.fadeTime = 1.2f;
            g.now = 100.0;
            expectWithinAbsoluteError (GlassNoteShape::removeBefore (noFade, g, 0.0f), 100.0 - 8.0, 1.0e-6);
        }

        beginTest ("V-018 pedal modes: held 60 %, full like a held key, lines, off");
        {
            using Mode = GlassNoteShape::PedalMode;

            const auto heldLook = GlassNoteShape::resolvePedal (Mode::held, PedalDisplay::off);
            expect (heldLook.display == PedalDisplay::held, "ignores the app setting");
            expectWithinAbsoluteError (heldLook.dim, 0.6f, 1.0e-6f);

            const auto fullLook = GlassNoteShape::resolvePedal (Mode::full, PedalDisplay::lines);
            expect (fullLook.display == PedalDisplay::held);
            expectWithinAbsoluteError (fullLook.dim, 1.0f, 1.0e-6f);

            expect (GlassNoteShape::resolvePedal (Mode::lines, PedalDisplay::held).display == PedalDisplay::lines);
            expect (GlassNoteShape::resolvePedal (Mode::off, PedalDisplay::held).display == PedalDisplay::off);

            // Full: the pedal-held part stays on the key in one pill (dim 1 = no step).
            auto p = params;
            p.pedal = fullLook.display;
            g.now = 12.5;
            const auto pill = GlassNoteShape::compute (pedalled, p, g);
            expectWithinAbsoluteError (pill.top, 550.0f, 1.0e-3f);
            expectWithinAbsoluteError (pill.bottom, 750.0f, 1.0e-3f);
            expect (! pill.hasStem);
        }

        beginTest ("V-018 velocity amount: 0 makes every pill the same width and brightness");
        {
            auto uniform = params;
            uniform.velocitySize = 0.0f;
            uniform.velocityBrightness = 0.0f;
            g.now = 11.0;

            auto soft = held;
            soft.velocity = 0.1f;
            const auto loud = GlassNoteShape::compute (held, uniform, g);
            const auto quiet = GlassNoteShape::compute (soft, uniform, g);
            expectWithinAbsoluteError (quiet.width, loud.width, 1.0e-4f);
            expectWithinAbsoluteError (quiet.brightness, loud.brightness, 1.0e-4f);
            expectWithinAbsoluteError (quiet.brightness, 1.0f, 1.0e-4f, "as if struck at full velocity");

            // Each can be set on its own; 0.5 = half the effect.
            auto sizeOnly = params;
            sizeOnly.velocityBrightness = 0.0f;
            const auto a = GlassNoteShape::compute (soft, sizeOnly, g);
            expect (a.width < loud.width);
            expectWithinAbsoluteError (a.brightness, 1.0f, 1.0e-4f);
            expectWithinAbsoluteError (GlassNoteShape::effectiveVelocity (0.2f, 0.5f), 0.6f, 1.0e-6f);
        }
    }
};

static GlassNotesTests glassNotesTests;
} // namespace glitter::render
