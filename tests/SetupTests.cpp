#include "render/BuiltInSetups.h"
#include "render/JsonValues.h"
#include "render/LayerRegistry.h"
#include "render/Setup.h"
#include "render/SetupLibrary.h"

#include <algorithm>

namespace glitter::render
{
class SetupTests final : public juce::UnitTest
{
public:
    SetupTests() : juce::UnitTest ("Setups", "Glitter") {}

    void runTest() override
    {
        testThemeJson();
        testSetupJson();
        testDefaults();
        testParams();
        testRegistry();
        testBuiltIns();
        testFiles();
        testLibrary();
        testGroups();
    }

private:
    static Setup parse (const juce::String& json)
    {
        Setup s;
        s.name = "unparsed";
        Setup::fromJson (json, s);
        return s;
    }

    void testThemeJson()
    {
        beginTest ("every built-in theme round-trips through JSON text exactly");
        {
            for (const auto& t : Theme::getBuiltInThemes())
            {
                const auto text = juce::JSON::toString (t.toVar());
                const auto back = Theme::fromVar (juce::JSON::parse (text));
                expect (back == t, t.name + " changed in a round trip: " + text);
            }
        }

        beginTest ("theme by name, by base + overrides, hex colours");
        {
            expect (Theme::fromVar ("aurora") == Theme::aurora());

            const auto t = Theme::fromVar (juce::JSON::parse (
                R"({ "base": "Dusk", "name": "My dusk", "hot": "#ff0000", "rail": [0, 0.5, 1],
                     "colouring": "single", "splitNote": 48, "unknownKey": 3, "sustained": "nope" })"));

            expect (t.name == "My dusk");
            expect (t.hot == Rgba { 1.0f, 0.0f, 0.0f, 1.0f });
            expect (t.rail == Rgba { 0.0f, 0.5f, 1.0f, 1.0f });
            expect (t.colouring == Theme::NoteColouring::single);
            expect (t.splitNote == 48);
            expect (t.sustained == Theme::dusk().sustained, "bad value keeps the base colour");
            expect (t.backgroundTop == Theme::dusk().backgroundTop, "missing keys come from the base");
        }

        beginTest ("theme from garbage is Midnight");
        {
            expect (Theme::fromVar (juce::var (42)) == Theme::midnight());
            expect (Theme::fromVar ("no such theme") == Theme::midnight());
        }
    }

    void testSetupJson()
    {
        beginTest ("setup round-trips through JSON text");
        {
            for (const auto& s : BuiltInSetups::getAll())
            {
                const auto json = s.toJson();
                Setup back;
                expect (Setup::fromJson (json, back).wasOk());
                expect (back.toJson() == json, s.name + ": second write differs");
                expect (back.name == s.name && back.theme == s.theme && back.noteSpeed == s.noteSpeed
                        && back.particleAmount == s.particleAmount && back.bloom == s.bloom
                        && back.bloomAmount == s.bloomAmount);
                expect (back.layers.size() == s.layers.size());

                for (size_t i = 0; i < s.layers.size(); ++i)
                {
                    expect (back.layers[i].type == s.layers[i].type);
                    expect (back.layers[i].enabled == s.layers[i].enabled);
                    expect (back.layers[i].overlay == s.layers[i].overlay);
                    expect (back.layers[i].params.size() == s.layers[i].params.size());
                }
            }
        }

        beginTest ("disabled and overlay layers survive a round trip");
        {
            Setup s;
            s.name = "Layers";
            s.layers[1].enabled = false;
            s.layers.push_back ({ "sparkle", true, true, {} });
            s.layers.back().params.set ("amount", 0.25);

            Setup back;
            expect (Setup::fromJson (s.toJson(), back).wasOk());
            expect (! back.layers[1].enabled);
            expect (back.layers[3].type == "sparkle" && back.layers[3].overlay);
            expectEquals ((double) back.layers[3].params["amount"], 0.25);
        }
    }

    void testDefaults()
    {
        beginTest ("missing keys take defaults; unknown keys are ignored");
        {
            const auto s = parse (R"({ "somethingNew": { "x": 1 } })");
            const Setup defaults;
            expect (s.name.isEmpty());
            expect (s.noteSpeed == defaults.noteSpeed && s.particleAmount == defaults.particleAmount);
            expect (s.bloom == defaults.bloom && s.bloomAmount == defaults.bloomAmount);
            expect (s.theme == Theme::midnight());
            expect (s.layers == Setup::getDefaultLayers());

            RenderSettings fromSetup, plain;
            fromSetup.vsync = false;
            s.applyTo (fromSetup);
            expect (! fromSetup.vsync, "vsync is not part of a setup");
            expect (fromSetup.noteSpeed == plain.noteSpeed && fromSetup.theme == plain.theme);
        }

        beginTest ("wrong types fall back, numbers are clamped");
        {
            const auto s = parse (R"({ "name": "  Odd  ", "noteSpeed": "fast", "particleAmount": 99,
                                       "bloom": "off", "bloomAmount": -3, "layers": "nope" })");
            const Setup defaults;
            expect (s.name == "Odd");
            expect (s.noteSpeed == defaults.noteSpeed);
            expectEquals (s.particleAmount, 2.0f);
            expect (! s.bloom);
            expectEquals (s.bloomAmount, 0.0f);
            expect (s.layers == Setup::getDefaultLayers(), "layers that aren't an array: defaults");
        }

        beginTest ("layer entries: bare type names, bad entries skipped, empty list kept");
        {
            const auto s = parse (R"({ "layers": [ "background", 7, {}, { "type": "trails", "enabled": false },
                                                    { "type": "particles", "params": { "gravity": -1 } } ] })");
            expect (s.layers.size() == 3);
            expect (s.layers[0].type == "background" && s.layers[0].params.isEmpty());
            expect (s.layers[1].type == "trails" && ! s.layers[1].enabled);
            expectEquals ((int) s.layers[2].params["gravity"], -1);

            expect (parse (R"({ "layers": [] })").layers.empty());
        }

        beginTest ("not a setup at all");
        {
            Setup s;
            s.name = "kept";
            expect (Setup::fromJson ("{ not json", s).failed());
            expect (Setup::fromJson ("[1, 2]", s).failed());
            expect (Setup::fromJson ("", s).failed());
            expect (Setup::fromJson ("\"text\"", s).failed());
            expect (s.name == "kept", "output untouched on failure");
        }
    }

    void testParams()
    {
        const ParamSpecs specs { ParamSpec::number ("width", "Width", 1.0f, 0.5f, 2.0f),
                                 ParamSpec::colour ("tint", "Tint", { 1.0f, 1.0f, 1.0f, 1.0f }),
                                 ParamSpec::toggle ("head", "Head", true),
                                 ParamSpec::choice ("style", "Style", { "gradient", "flat", "inverted" }, 0) };

        beginTest ("params: defaults for missing values");
        {
            const auto p = LayerParams::resolve (specs, {});
            expect (p.size() == 4);
            expectEquals (p.getNumber ("width"), 1.0f);
            expect (p.getColour ("tint") == Rgba { 1.0f, 1.0f, 1.0f, 1.0f });
            expect (p.getToggle ("head"));
            expectEquals (p.getChoice ("style"), 0);
        }

        beginTest ("params: given values, clamped, by name, wrong types and unknown names ignored");
        {
            juce::NamedValueSet given;
            given.set ("width", 9.0);
            given.set ("tint", "#00ff0080");
            given.set ("head", false);
            given.set ("style", "Inverted");
            given.set ("other", 1);

            auto p = LayerParams::resolve (specs, given);
            expectEquals (p.getNumber ("width"), 2.0f);
            expectWithinAbsoluteError (p.getColour ("tint").a, 128.0f / 255.0f, 1.0e-6f);
            expect (p.getColour ("tint").g == 1.0f && p.getColour ("tint").r == 0.0f);
            expect (! p.getToggle ("head"));
            expectEquals (p.getChoice ("style"), 2);

            given.set ("width", "wide");
            given.set ("tint", juce::var (3));
            given.set ("style", 1);
            p = LayerParams::resolve (specs, given);
            expectEquals (p.getNumber ("width"), 1.0f);
            expect (p.getColour ("tint") == Rgba { 1.0f, 1.0f, 1.0f, 1.0f });
            expectEquals (p.getChoice ("style"), 1);

            given.set ("style", "sideways");
            expectEquals (LayerParams::resolve (specs, given).getChoice ("style"), 0);

            const auto back = LayerParams::resolve (specs, LayerParams::resolve (specs, given).toNamedValues());
            expectEquals (back.getChoice ("style"), 0);
            expect (back.getColour ("tint") == Rgba { 1.0f, 1.0f, 1.0f, 1.0f });
        }

        beginTest ("numbers written in shortest float form");
        {
            expect (juce::JSON::toString (json::fromFloat (0.02f)) == "0.02");
            juce::Array<juce::var> array { json::fromFloat (0.1f), json::fromFloat (0.123456789f) };
            const auto back = juce::JSON::parse (juce::JSON::toString (array));
            expectEquals ((float) (double) back[0], 0.1f);
            expectEquals ((float) (double) back[1], 0.123456789f);
        }
    }

    void testRegistry()
    {
        beginTest ("layer registry: add, find");  // (duplicates / empty ids jassert, so not run here)
        {
            LayerRegistry registry;
            const LayerType::Factory noLayer = [] () -> RenderLayer* { return nullptr; };
            expect (registry.add ({ "glow", "Glow", { ParamSpec::number ("amount", "Amount", 1.0f, 0.0f, 2.0f) }, noLayer }));
            expect (registry.add ({ "rain", "Rain", {}, noLayer }));

            expect (registry.size() == 2);
            expect (registry.find ("glow") != nullptr && registry.find ("glow")->displayName == "Glow");
            expect (registry.find ("glow")->params.size() == 1);
            expect (registry.find ("snow") == nullptr);
            expect (registry.find ("Glow") == nullptr, "ids are exact");
            expect (registry.getTypeIds() == juce::StringArray { "glow", "rain" });
        }
    }

    void testBuiltIns()
    {
        beginTest ("built-ins: Midnight first and equal to the original look, names unique");
        {
            const auto all = BuiltInSetups::getAll();
            expect (all.size() >= 2);
            expect (all[0].name == "Midnight");

            const auto& m = all[0];
            const RenderSettings original;
            expect (m.theme == Theme::midnight());
            expect (m.noteSpeed == original.noteSpeed && m.particleAmount == original.particleAmount
                    && m.bloom == original.bloom && m.bloomAmount == original.bloomAmount);
            expect (m.layers == Setup::getDefaultLayers());

            for (const auto& l : m.layers)
                expect (l.params.isEmpty(), "Midnight uses every layer's defaults");

            for (size_t i = 0; i < all.size(); ++i)
                for (size_t j = i + 1; j < all.size(); ++j)
                    expect (! all[i].name.equalsIgnoreCase (all[j].name));

            expect (BuiltInSetups::getDefault() == all[0]);
        }
    }

    void testFiles()
    {
        beginTest ("bad files are reported and skipped, good ones load");
        {
            juce::TemporaryFile tempDir;
            const auto folder = tempDir.getFile();
            expect (folder.createDirectory().wasOk());

            folder.getChildFile ("b-good.json").replaceWithText (R"({ "name": "Good one", "noteSpeed": 300 })");
            folder.getChildFile ("a-no-name.json").replaceWithText (R"({ "theme": "Mono" })");
            folder.getChildFile ("c-broken.json").replaceWithText ("{ \"name\": ");
            folder.getChildFile ("d-array.json").replaceWithText ("[ 1, 2, 3 ]");
            folder.getChildFile ("e-empty.json").create();
            folder.getChildFile ("f-binary.json").replaceWithData ("\xff\xfe\x00\x01garbage", 12);
            folder.getChildFile ("notes.txt").replaceWithText ("{}");

            std::vector<Setup> setups;
            juce::StringArray problems;
            SetupLibrary::loadFolder (folder, setups, problems);

            expect (setups.size() == 2);
            expect (problems.size() == 4, problems.joinIntoString ("; "));
            expect (setups[0].name == "a-no-name", "named after the file, sorted by file name");
            expect (setups[0].theme == Theme::mono());
            expect (setups[1].name == "Good one" && setups[1].noteSpeed == 300.0f);

            SetupLibrary::loadFolder (folder.getChildFile ("missing"), setups, problems);
            expect (setups.size() == 2, "missing folder: nothing, no crash");

            folder.deleteRecursively();
        }

        beginTest ("save and load a setup file");
        {
            juce::TemporaryFile tempDir;
            const auto file = tempDir.getFile().getChildFile ("sub").getChildFile ("mine.json");
            auto s = BuiltInSetups::getAll()[1];
            s.name = "Mine";
            expect (s.saveTo (file).wasOk());

            Setup back;
            expect (Setup::loadFrom (file, back).wasOk());
            expect (back.toJson() == s.toJson());
            tempDir.getFile().deleteRecursively();
        }
    }

    void testLibrary()
    {
        beginTest ("library: built-ins then user setups, unique names, cycling");
        {
            juce::TemporaryFile tempDir;
            const auto folder = tempDir.getFile();
            folder.createDirectory();
            folder.getChildFile ("1.json").replaceWithText (R"({ "name": "midnight" })");
            folder.getChildFile ("2.json").replaceWithText (R"({ "name": "Rainy day" })");
            folder.getChildFile ("3.json").replaceWithText ("oops");

            SetupLibrary library;
            library.reload (folder);
            const auto numBuiltIn = (int) BuiltInSetups::getAll().size();

            expect ((int) library.getSetups().size() == numBuiltIn + 2);
            expect (library.getProblems().size() == 1);
            expect (library.indexOf ("Midnight") == 0);
            expect (library.indexOf ("midnight (2)") == numBuiltIn, "user copy of a built-in name renamed");
            expect (library.indexOf ("RAINY DAY") == numBuiltIn + 1);
            expect (library.find ("nothing") == nullptr);

            const auto last = library.getSetups().back().name;
            expect (library.getRelative ("Midnight", 1)->name == library.getSetups()[1].name);
            expect (library.getRelative ("Midnight", -1)->name == last, "wraps backwards");
            expect (library.getRelative (last, 1)->name == "Midnight", "wraps forwards");
            expect (library.getRelative ("unknown", 1)->name == "Midnight");
            expect (library.getRelative ("unknown", -1)->name == last);

            folder.deleteRecursively();
        }
    }

    // V-020. The number of Featured setups isn't fixed here: others add to that group.
    static juce::String nameAt (const SetupLibrary& library, int index)
    {
        return library.getSetups()[(size_t) index].name;
    }

    static void writeSetup (const juce::File& folder, const juce::String& setupName)
    {
        folder.getChildFile (setupName + ".json").replaceWithText ("{ \"name\": \"" + setupName + "\" }");
    }

    /** Steps once round the group both ways from its first setup. */
    void checkStepping (const SetupLibrary& library, SetupGroup group)
    {
        const auto members = library.getGroupMembers (group);
        const auto count = (int) members.size();
        expect (count > 0);

        for (int i = 0; i < count; ++i)
        {
            const auto setupName = nameAt (library, members[(size_t) i]);
            expect (library.getRelativeInGroup (setupName, 1)->name == nameAt (library, members[(size_t) ((i + 1) % count)]));
            expect (library.getRelativeInGroup (setupName, -1)->name == nameAt (library, members[(size_t) ((i + count - 1) % count)]));

            const auto position = library.getGroupPosition (setupName);
            expect (position.has_value() && position->group == group && position->index == i && position->count == count);
        }
    }

    void testGroups()
    {
        juce::TemporaryFile tempDir;
        const auto folder = tempDir.getFile();
        folder.createDirectory();

        beginTest ("groups: membership follows the order number or the user's file");
        {
            const auto all = BuiltInSetups::getAllWithGroups();
            expect (all.size() == BuiltInSetups::getAll().size());
            expect (std::is_sorted (all.begin(), all.end(), [] (const auto& a, const auto& b) { return a.order < b.order; }));

            writeSetup (folder, "Alpha");
            writeSetup (folder, "Beta");
            writeSetup (folder, "Night Prelude");   // a user file never counts as Featured

            SetupLibrary library;
            library.reload (folder);

            for (const auto& s : all)
            {
                expect (library.getGroupPosition (s.setup.name)->group == s.group);

                if (! s.setup.name.startsWith ("Wada"))   // those choose their own: WadaSetupTests
                    expect (s.group == (s.order >= BuiltInSetups::firstFeaturedOrder ? SetupGroup::featured : SetupGroup::basic));
            }

            expect (library.getGroupPosition ("midnight")->group == SetupGroup::basic);
            expect (library.getGroupPosition ("Night Prelude")->group == SetupGroup::featured);
            expect (library.getGroupPosition ("Night Prelude (2)")->group == SetupGroup::user);
            expect (library.getGroupMembers (SetupGroup::user).size() == 3);
            expect (! library.getGroupPosition ("nothing").has_value());

            size_t total = 0;

            for (const auto group : SetupLibrary::allGroups)
            {
                total += library.getGroupMembers (group).size();
                expect (SetupLibrary::getGroupName (group).isNotEmpty());
            }

            expect (total == library.getSetups().size(), "every setup is in exactly one group");
            expect (SetupLibrary::allGroups[0] == SetupGroup::featured, "Featured is shown first");

            beginTest ("groups: stepping stays in the group and wraps both ways");
            for (const auto group : SetupLibrary::allGroups)
                checkStepping (library, group);

            expect (library.getRelativeInGroup ("Beta", -5)->name == "Night Prelude (2)", "several steps at once");
        }

        beginTest ("groups: next group returns to the setup last shown there");
        {
            SetupLibrary library;
            library.reload (folder);
            const auto featured = nameAt (library, library.getGroupMembers (SetupGroup::featured).front());

            // Nothing shown yet: each group's first.
            expect (library.getFromNextGroup (featured)->name == "Wada 1");   // V-023
            expect (library.getFromNextGroup ("Wada 1")->name == "Midnight");
            expect (library.getFromNextGroup ("Midnight")->name == "Alpha");
            expect (library.getFromNextGroup ("Alpha")->name == featured, "wraps");

            library.rememberShown ("AURORA");
            library.rememberShown ("Beta");
            library.rememberShown ("nothing");
            expect (library.getFromNextGroup ("Wada 1")->name == "Aurora");
            expect (library.getFromNextGroup ("Aurora")->name == "Beta");

            library.reloadFolder();
            expect (library.getFromNextGroup ("Aurora")->name == "Beta", "kept across a reload");

            expect (folder.getChildFile ("Beta.json").deleteFile());
            library.reloadFolder();
            expect (library.getFromNextGroup ("Aurora")->name == "Alpha", "the remembered one is gone: the first");
        }

        beginTest ("groups: one setup steps to itself; an empty group is skipped; unknown names");
        {
            for (const auto& file : folder.findChildFiles (juce::File::findFiles, false))
                file.deleteFile();

            writeSetup (folder, "Only");
            SetupLibrary library;
            library.reload (folder);
            checkStepping (library, SetupGroup::user);
            expect (library.getRelativeInGroup ("Only", 1)->name == "Only");
            expect (library.getRelativeInGroup ("Only", -1)->name == "Only");
            library.rememberShown ("Only");

            expect (folder.getChildFile ("Only.json").deleteFile());
            library.reloadFolder();
            const auto featured = nameAt (library, library.getGroupMembers (SetupGroup::featured).front());
            expect (library.getGroupMembers (SetupGroup::user).empty());
            expect (library.getFromNextGroup ("Midnight")->name == featured, "My setups is empty: skipped");

            expect (library.getRelativeInGroup ("unknown", 1)->name == "Midnight", "as getRelative()");
            expect (library.getRelativeInGroup ("unknown", -1)->name == library.getSetups().back().name);
            expect (library.getFromNextGroup ("unknown")->name == featured);

            const SetupLibrary empty;
            expect (empty.getRelativeInGroup ("Midnight", 1) == nullptr);
            expect (empty.getFromNextGroup ("Midnight") == nullptr);
        }

        folder.deleteRecursively();
    }
};

static SetupTests setupTests;
} // namespace glitter::render
