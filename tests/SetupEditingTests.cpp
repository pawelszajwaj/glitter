#include "render/JsonValues.h"
#include "render/LayerParams.h"
#include "render/Setup.h"
#include "render/SetupLibrary.h"

namespace glitter::render
{
/** V-006: the file parameter type, the setup JSON for the new keyboard / particles /
    background parameters, and saving / renaming / deleting user setups. */
class SetupEditingTests final : public juce::UnitTest
{
public:
    SetupEditingTests() : juce::UnitTest ("Setup editing", "Glitter") {}

    void runTest() override
    {
        testFileParams();
        testNewParamsJson();
        testUserSetups();
    }

private:
    void testFileParams()
    {
        const ParamSpecs specs { ParamSpec::file ("image", "Picture", "*.png;*.jpg"),
                                 ParamSpec::choice ("imageFit", "Fit", { "cover", "contain", "stretch" }, 0),
                                 ParamSpec::number ("imageOpacity", "Opacity", 1.0f, 0.0f, 1.0f) };

        beginTest ("file param: default empty, a path, wrong types ignored");
        {
            expect (specs[0].type == ParamType::file);
            expect (specs[0].fileFilter == "*.png;*.jpg");

            const auto none = LayerParams::resolve (specs, {});
            expect (none.getFile ("image").isEmpty());

            juce::NamedValueSet given;
            given.set ("image", "  C:\\Pictures\\sky.jpg ");
            given.set ("imageOpacity", 0.5);
            const auto p = LayerParams::resolve (specs, given);
            expectEquals (p.getFile ("image"), juce::String ("C:\\Pictures\\sky.jpg"));
            expectEquals (p.getNumber ("imageOpacity"), 0.5f);

            juce::NamedValueSet wrong;
            wrong.set ("image", 42);
            expect (LayerParams::resolve (specs, wrong).getFile ("image").isEmpty());
        }

        beginTest ("file param round-trips through toNamedValues");
        {
            juce::NamedValueSet given;
            given.set ("image", "/home/me/pic.png");
            given.set ("imageFit", "contain");
            const auto values = LayerParams::resolve (specs, given).toNamedValues();
            expectEquals (values["image"].toString(), juce::String ("/home/me/pic.png"));
            expectEquals (values["imageFit"].toString(), juce::String ("contain"));

            const auto again = LayerParams::resolve (specs, values);
            expectEquals (again.getFile ("image"), juce::String ("/home/me/pic.png"));
            expectEquals (again.getChoice ("imageFit"), 1);
        }
    }

    void testNewParamsJson()
    {
        beginTest ("keyboard entry, particle and background params survive a JSON round trip");
        {
            Setup s;
            s.name = "Edited";
            s.layers[0].params.set ("image", "C:\\Users\\me\\Pictures\\night sky.jpg");
            s.layers[0].params.set ("imageOpacity", json::fromFloat (0.5f));
            s.layers[0].params.set ("imageFit", "cover");
            s.layers[2].params.set ("burstsOn", false);
            s.layers[2].params.set ("colourSource", "custom");
            s.layers[2].params.set ("customColour", json::fromColour ({ 1.0f, 0.2f, 0.6f, 1.0f }));

            SetupLayer keyboard;
            keyboard.type = "keyboard";
            keyboard.params.set ("lightKeys", false);
            keyboard.params.set ("glowStrength", json::fromFloat (2.5f));
            s.layers.push_back (keyboard);

            Setup back;
            expect (Setup::fromJson (s.toJson(), back).wasOk());
            expect (back == s, "changed in a round trip: " + s.toJson());
            expectEquals (back.layers[0].params["image"].toString(), juce::String ("C:\\Users\\me\\Pictures\\night sky.jpg"));
            expect (back.layers.back().type == "keyboard");
            expect (! (bool) back.layers.back().params["lightKeys"]);
        }

        beginTest ("a hidden keyboard entry is kept");
        {
            Setup s;
            expect (Setup::fromJson (R"({ "name": "No keys", "layers": [ "background", { "type": "keyboard", "enabled": false } ] })", s).wasOk());
            expectEquals ((int) s.layers.size(), 2);
            expect (s.layers[1].type == "keyboard" && ! s.layers[1].enabled);
        }
    }

    void testUserSetups()
    {
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("GlitterSetupEditingTests-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()));
        folder.deleteRecursively();

        SetupLibrary library;
        library.reload (folder);
        const auto numBuiltIn = (int) library.getSetups().size();
        const auto builtInName = library.getSetups().front().name;

        beginTest ("built-ins are built-in; names are taken case-insensitively");
        {
            expect (library.isBuiltIn (builtInName));
            expect (library.getFile (builtInName) == juce::File());
            expect (library.isNameTaken (builtInName.toUpperCase()));
            expect (! library.isNameTaken (builtInName, builtInName), "its own name is free for itself");
            expect (library.isNameTaken ("  "), "empty names are taken");
            expect (! library.isNameTaken ("Something new"));
        }

        beginTest ("saving a built-in's name is refused; a new name makes a file");
        {
            auto s = *library.find (builtInName);
            expect (library.saveUserSetup (s).failed());
            expect (! folder.getChildFile (builtInName + ".json").exists());

            s.name = "My: setup?";   // not a legal file name as it is
            s.noteSpeed = 333.0f;
            expect (library.saveUserSetup (s).wasOk());
            expectEquals ((int) library.getSetups().size(), numBuiltIn + 1);
            expect (! library.isBuiltIn ("My: setup?"));

            const auto file = library.getFile ("My: setup?");
            expect (file.existsAsFile() && file.getParentDirectory() == folder, file.getFullPathName());
            expectEquals (library.find ("My: setup?")->noteSpeed, 333.0f);
        }

        beginTest ("saving again overwrites the same file");
        {
            auto s = *library.find ("My: setup?");
            const auto file = library.getFile (s.name);
            s.noteSpeed = 444.0f;
            expect (library.saveUserSetup (s).wasOk());
            expect (library.getFile (s.name) == file);
            expectEquals (folder.getNumberOfChildFiles (juce::File::findFiles, "*.json"), 1);
            expectEquals (library.find (s.name)->noteSpeed, 444.0f);
        }

        beginTest ("new files never overwrite another file");
        {
            folder.getChildFile ("Clash.json").replaceWithText ("not json");
            const auto f = SetupLibrary::makeNewFile (folder, "Clash");
            expect (f.getFileName() == "Clash 2.json", f.getFileName());
            expect (SetupLibrary::makeNewFile (folder, "  ").getFileName() == "Setup.json");
            folder.getChildFile ("Clash.json").deleteFile();
        }

        beginTest ("rename: the file follows the name; taken names and built-ins refused");
        {
            const auto oldFile = library.getFile ("My: setup?");
            expect (library.renameUserSetup ("My: setup?", builtInName).failed());
            expect (library.renameUserSetup (builtInName, "Other").failed());
            expect (library.renameUserSetup ("Nope", "Other").failed());

            expect (library.renameUserSetup ("My: setup?", "Renamed").wasOk());
            expect (library.find ("My: setup?") == nullptr);
            expect (library.find ("Renamed") != nullptr);
            expectEquals (library.find ("Renamed")->noteSpeed, 444.0f);
            expect (! oldFile.exists());
            expect (library.getFile ("Renamed").getFileName() == "Renamed.json");

            expect (library.renameUserSetup ("Renamed", "renamed").wasOk(), "a change of case is fine");
            expect (library.find ("renamed") != nullptr);
            expectEquals (folder.getNumberOfChildFiles (juce::File::findFiles, "*.json"), 1);
        }

        beginTest ("delete: user setups only");
        {
            expect (library.deleteUserSetup (builtInName, false).failed());
            expect (library.find (builtInName) != nullptr);

            const auto file = library.getFile ("renamed");
            expect (library.deleteUserSetup ("renamed", false).wasOk());
            expect (! file.exists());
            expect (library.find ("renamed") == nullptr);
            expectEquals ((int) library.getSetups().size(), numBuiltIn);
        }

        folder.deleteRecursively();
    }
};

static SetupEditingTests setupEditingTests;
} // namespace glitter::render
