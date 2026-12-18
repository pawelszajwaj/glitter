#include "render/JsonValues.h"
#include "render/SetupLibrary.h"
#include "render/WadaColours.h"
#include "render/WadaSetups.h"

#include <set>

namespace glitter::render
{
/** V-023: the colour data, the rules that give each colour a job, and the Wada groups. */
class WadaSetupTests final : public juce::UnitTest
{
public:
    WadaSetupTests() : juce::UnitTest ("Wada setups", "Glitter") {}

    void runTest() override
    {
        testData();
        testSetups();
        testKnownLooks();
        testGroups();
        testSteppingAndCycling();
    }

private:
    using Colouring = Theme::NoteColouring;

    // The user's favourites (2026-12-18). The same list is in WadaSetups.cpp.
    const std::vector<int> expectedFavourites { 1, 2, 117, 128, 139, 147, 181, 183, 189, 193, 202, 218, 309, 337 };

    static juce::String hex (const Rgba& c)
    {
        const auto byte = [] (float v) { return juce::String::toHexString (juce::roundToInt (v * 255.0f)).paddedLeft ('0', 2); };
        return byte (c.r) + byte (c.g) + byte (c.b);
    }

    static juce::NamedValueSet keyboardOf (const Setup& s)
    {
        for (const auto& l : s.layers)
            if (l.type == "keyboard")
                return l.params;

        return {};
    }

    void testData()
    {
        beginTest ("data: 159 colours; 120 pairs, 120 triples, 108 quads; every index valid, every colour used");
        expect (wada::colours.size() == 159);
        expect (wada::pairs.size() == 120 && wada::triples.size() == 120 && wada::quads.size() == 108);

        std::set<juce::String> names;
        std::set<int> used;

        for (const auto& c : wada::colours)
            names.insert (c.name);

        const auto check = [&] (const auto& combinations)
        {
            for (const auto& combination : combinations)
            {
                std::set<int> colours (combination.begin(), combination.end());
                expect (colours.size() == combination.size(), "no colour twice");
                expect (*colours.rbegin() < (int) wada::colours.size());
                used.insert (colours.begin(), colours.end());
            }
        };

        check (wada::pairs);
        check (wada::triples);
        check (wada::quads);
        expect (names.size() == wada::colours.size(), "colour names are unique");
        expect (used.size() == wada::colours.size());
    }

    void testSetups()
    {
        beginTest ("all 348: built in, layers, at most two note colours, round trip");
        SetupLibrary library;
        library.reload (juce::File());
        std::set<juce::String> allNames;

        for (const auto& s : library.getSetups())
            allNames.insert (s.name.toLowerCase());

        expect (allNames.size() == library.getSetups().size(), "no name was used twice");

        for (int number = 1; number <= WadaSetups::numCombinations; ++number)
        {
            const auto* s = library.find ("wada " + juce::String (number));
            expect (s != nullptr, "Wada " + juce::String (number));

            if (s == nullptr)
                continue;

            expect (s->name == "Wada " + juce::String (number));
            expect (s->description.contains ("Combination " + juce::String (number) + " "));
            expect (s->layers.size() == 4 && s->layers.back().type == "keyboard");

            const auto& t = s->theme;
            expect (t.colouring == Colouring::single || t.colouring == Colouring::hands
                        || t.colouring == Colouring::velocity || t.colouring == Colouring::drift,
                    s->name + ": no gradient, rainbow or pitch classes");
            expect (t.driftStops == 2 && ! t.driftWheel && t.driftSeconds == 45.0f);

            std::set<juce::String> noteColours { hex (t.leftHand), hex (t.rightHand), hex (t.sustained) };
            for (const auto& c : t.palette)
                noteColours.insert (hex (c));

            expect (noteColours.size() == (t.colouring == Colouring::single ? 1u : 2u), s->name + ": note colours");

            // A third colour only as the light line, the same along the whole keyboard.
            const auto keyboard = keyboardOf (*s);
            const auto rim = keyboard["rimColour"].toString();
            expect (rim == "custom" ? keyboard.contains ("rimCustomColour")
                                    : rim == (t.colouring == Colouring::hands ? "theme" : "drift"), s->name + ": light line");

            Setup back;
            expect (Setup::fromJson (s->toJson(), back).wasOk() && back == *s, s->name + ": round trip");
        }

        expect (library.find ("Wada 0") == nullptr && library.find ("Wada 349") == nullptr);
    }

    void testKnownLooks()
    {
        struct Known
        {
            int number;
            Colouring colouring;
            const char* low;
            const char* high;
            const char* top;
            const char* bottom;
            const char* lightLine;   // a colour of its own, or ""
            const char* firstColour;
        };

        // From the study the user judged (V-022, tools/model.js).
        const Known known[] {
            { 1,   Colouring::hands,    "ef712e", "00a5b9", "000b0e", "00191d", "",       "English Red" },
            { 2,   Colouring::single,   "f99d1b", "f99d1b", "030f1a", "071d2d", "",       "Yellow Orange" },
            { 128, Colouring::hands,    "62c6bf", "f8b6ba", "0d0710", "1c1220", "b385c5", "" },
            { 139, Colouring::drift,    "97acc8", "b6bfc1", "030d26", "051230", "",       "" },
            { 183, Colouring::single,   "848691", "848691", "190620", "2c0f35", "a45a73", "" },
            { 193, Colouring::hands,    "00a8a1", "f48067", "000c0b", "001918", "fbe6a0", "" },
            { 309, Colouring::drift,    "f3a257", "f68c50", "0c0d19", "181a2c", "",       "" },
            { 3,   Colouring::velocity, "d6822c", "ffefae", "120701", "231102", "",       "" },
        };

        beginTest ("known combinations come out as in the study");

        for (const auto& k : known)
        {
            const auto s = WadaSetups::make (k.number);
            const auto& t = s.theme;
            expect (t.colouring == k.colouring, s.name);
            expectEquals (hex (t.leftHand), juce::String (k.low), s.name);
            expectEquals (hex (t.rightHand), juce::String (k.high), s.name);
            expectEquals (hex (t.getNoteColour (30, 21, 108, 0.0f)), juce::String (k.low), s.name);
            expectEquals (hex (t.backgroundTop), juce::String (k.top), s.name);
            expectEquals (hex (t.backgroundBottom), juce::String (k.bottom), s.name);
            expect (s.description.startsWith (k.firstColour), s.description);

            Rgba line;
            const auto keyboard = keyboardOf (s);
            expectEquals (json::toColour (keyboard["rimCustomColour"], line) ? hex (line) : juce::String(),
                          juce::String (k.lightLine), s.name);
        }
    }

    void testGroups()
    {
        beginTest ("groups: each combination in exactly one, in the book's order; the 14 favourites");
        SetupLibrary library;
        library.reload (juce::File());

        std::vector<int> expected[4];   // favourites, 2, 3, 4 colours

        for (int number = 1; number <= WadaSetups::numCombinations; ++number)
        {
            const bool favourite = std::find (expectedFavourites.begin(), expectedFavourites.end(), number) != expectedFavourites.end();
            expected[favourite ? 0 : number <= 120 ? 1 : number <= 240 ? 2 : 3].push_back (number);
        }

        expect (expected[0].size() == 14 && expected[1].size() == 117 && expected[2].size() == 111 && expected[3].size() == 106);

        const SetupGroup groups[] { SetupGroup::wadaFavourites, SetupGroup::wadaTwo, SetupGroup::wadaThree, SetupGroup::wadaFour };

        for (size_t g = 0; g < std::size (groups); ++g)
        {
            std::vector<int> actual;

            for (const auto i : library.getGroupMembers (groups[g]))
                actual.push_back (library.getSetups()[(size_t) i].name.fromLastOccurrenceOf (" ", false, false).getIntValue());

            expect (actual == expected[g], SetupLibrary::getGroupName (groups[g]));
        }

        expect (library.indexOf ("Midnight") == 0);

        for (const auto group : { SetupGroup::featured, SetupGroup::basic })
            for (const auto i : library.getGroupMembers (group))
                expect (! library.getSetups()[(size_t) i].name.startsWith ("Wada"));
    }

    void testSteppingAndCycling()
    {
        beginTest ("F6 steps inside a large group; Ctrl+F6 skips the large groups and gets out of them");
        juce::TemporaryFile tempDir;
        const auto folder = tempDir.getFile();
        folder.createDirectory();
        folder.getChildFile ("Mine.json").replaceWithText ("{ \"name\": \"Mine\" }");

        SetupLibrary library;
        library.reload (folder);
        const auto next = [&library] (const juce::String& from) { return library.getFromNextGroup (from)->name; };
        const auto step = [&library] (const juce::String& from, int steps) { return library.getRelativeInGroup (from, steps)->name; };

        expectEquals (next ("Night Prelude"), juce::String ("Wada 1"));
        expectEquals (next ("Wada 139"), juce::String ("Midnight"));
        expectEquals (next ("Midnight"), juce::String ("Mine"));
        expect (library.getGroupPosition (next ("Mine"))->group == SetupGroup::featured);

        // Favourites wrap among themselves; a large group steps over them.
        expectEquals (step ("Wada 2", 1), juce::String ("Wada 117"));
        expectEquals (step ("Wada 1", -1), juce::String ("Wada 337"));
        expectEquals (step ("Wada 116", 1), juce::String ("Wada 118"));
        expectEquals (step ("Wada 120", 1), juce::String ("Wada 3"));
        expectEquals (step ("Wada 121", -1), juce::String ("Wada 240"));
        expectEquals (step ("Wada 348", 1), juce::String ("Wada 241"));

        // Out of a large group: on to Basic. Having been there doesn't make Ctrl+F6 go back.
        for (const auto* shown : { "Wada 50", "Wada 150", "Wada 250" })
        {
            library.rememberShown (shown);
            expectEquals (next (shown), juce::String ("Midnight"));
        }

        library.rememberShown ("Wada 202");
        expectEquals (next ("Night Prelude"), juce::String ("Wada 202"), "back to the favourite last shown");

        for (const auto group : SetupLibrary::allGroups)
        {
            const bool large = library.getGroupMembers (group).size() > 100;
            expect (SetupLibrary::isInGroupCycle (group) == ! large, SetupLibrary::getGroupName (group));
        }

        folder.deleteRecursively();
    }
};

static WadaSetupTests wadaSetupTests;
} // namespace glitter::render
