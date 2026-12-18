#include "audio/AudioOptions.h"
#include "audio/AudioSettings.h"
#include "audio/NoteMidi.h"
#include "audio/PluginSearch.h"

namespace glitter
{
class AudioLaneTests final : public juce::UnitTest
{
public:
    AudioLaneTests() : juce::UnitTest ("Audio lane (settings, MIDI conversion, flags)", "Glitter") {}

    void runTest() override
    {
        using namespace glitter::audio;

        beginTest ("A missing plugin is scanned for once; a new scan or choice tries again");
        {
            using Attempt = PluginSearch::Attempt;
            PluginSearch search;

            expect (search.shouldScanFor ("Gone", Attempt::chosen));
            expect (! search.scanStarting());
            expectEquals (search.getWaiting(), juce::String ("Gone"));

            // The scan finishes without it: no second scan.
            expectEquals (search.takeWaiting(), juce::String ("Gone"));
            expect (! search.shouldScanFor ("Gone", Attempt::afterScan));
            expectEquals (search.getMissing(), juce::String ("Gone"));
            expect (search.takeWaiting().isEmpty());

            // Rescan or a new folder: it waits for that scan, and is missing again after it.
            expect (search.scanStarting());
            expect (search.getMissing().isEmpty());
            expectEquals (search.takeWaiting(), juce::String ("Gone"));
            expect (! search.shouldScanFor ("Gone", Attempt::afterScan));

            // Chosen again: one more scan.
            expect (search.shouldScanFor ("Gone", Attempt::chosen));
            expectEquals (search.getWaiting(), juce::String ("Gone"));

            // Another plugin chosen while the scan runs replaces it.
            search.waitForScan ("Other");
            expectEquals (search.takeWaiting(), juce::String ("Other"));

            // Once something has loaded, later scans load nothing.
            search.reset();
            expect (! search.scanStarting());
            expect (search.takeWaiting().isEmpty());
        }

        beginTest ("NoteOn / NoteOff / Sustain become the right MIDI");
        {
            const auto on = toMidiMessage (NoteEvent::noteOn (60, 1.0f, 0.0));
            expect (on.isNoteOn());
            expectEquals (on.getNoteNumber(), 60);
            expectEquals ((int) on.getVelocity(), 127);
            expectEquals (on.getChannel(), 1);

            const auto quiet = toMidiMessage (NoteEvent::noteOn (61, 0.001f, 0.0));
            expect (quiet.isNoteOn());
            expectEquals ((int) quiet.getVelocity(), 1);

            const auto zeroOn = toMidiMessage (NoteEvent::noteOn (62, 0.0f, 0.0));
            expect (zeroOn.isNoteOff());

            const auto off = toMidiMessage (NoteEvent::noteOff (60, 0.0));
            expect (off.isNoteOff());
            expectEquals (off.getNoteNumber(), 60);

            const auto down = toMidiMessage (NoteEvent::sustain (true, 0.0));
            expect (down.isSustainPedalOn());
            expectEquals (down.getControllerValue(), 127);

            const auto up = toMidiMessage (NoteEvent::sustain (false, 0.0));
            expect (up.isSustainPedalOff());

            NoteEvent half { NoteEvent::Type::Sustain, 0, 0.5f, 0.0 };
            expectEquals (toMidiMessage (half).getControllerValue(), 64);
        }

        beginTest ("AudioSettings round-trips through XML and a file");
        {
            AudioSettings s;
            s.listenOnly = true;
            s.pluginName = "Some Piano";
            s.bufferSize = 64;
            s.deviceStateXml = "<DEVICESETUP deviceType=\"ASIO\" audioOutputDeviceName=\"Focusrite USB ASIO\" audioDeviceBufferSize=\"64\"/>";
            s.pluginStateName = "Some Piano";
            const char bytes[] = { 1, 2, 3, 0, 4, 5 };
            s.pluginState.append (bytes, sizeof (bytes));
            s.streamCopy = true;
            s.streamCopyDevice = "CABLE Input (VB-Audio Virtual Cable)";
            s.streamCopyGain = 0.5f;

            const auto check = [this, &s] (const AudioSettings& r)
            {
                expect (r.listenOnly);
                expectEquals (r.pluginName, s.pluginName);
                expectEquals (r.bufferSize, 64);
                expect (r.pluginState == s.pluginState);
                expectEquals (r.pluginStateName, s.pluginStateName);
                expect (r.streamCopy);
                expectEquals (r.streamCopyDevice, s.streamCopyDevice);
                expectWithinAbsoluteError (r.streamCopyGain, 0.5f, 1.0e-6f);

                auto device = juce::parseXML (r.deviceStateXml);
                expect (device != nullptr && device->hasTagName ("DEVICESETUP"));
                if (device != nullptr)
                    expectEquals (device->getStringAttribute ("deviceType"), juce::String ("ASIO"));
            };

            check (AudioSettings::fromXml (*s.toXml()));

            juce::TemporaryFile temp (".xml");
            expect (s.save (temp.getFile()));
            check (AudioSettings::load (temp.getFile()));
        }

        beginTest ("each plugin keeps its own state when switching back and forth");
        {
            const juce::MemoryBlock piano ("piano", 5), synth ("synth", 5), synth2 ("synth2", 6);
            AudioSettings s;
            s.storePluginState ("Addictive Keys", piano);
            s.storePluginState ("SQ8L", synth);
            s.storePluginState ("SQ8L", synth2);

            const auto r = AudioSettings::fromXml (*s.toXml());
            expectEquals (r.pluginStateName, juce::String ("SQ8L"));
            expect (r.findPluginState ("sq8l") != nullptr && *r.findPluginState ("sq8l") == synth2);
            expect (r.findPluginState ("Addictive Keys") != nullptr && *r.findPluginState ("Addictive Keys") == piano);
            expect (r.findPluginState ("Something Else") == nullptr);

            s.storePluginState ("Addictive Keys", piano);
            expectEquals (static_cast<int> (s.otherPluginStates.size()), 1);
            expect (*s.findPluginState ("SQ8L") == synth2);
        }

        beginTest ("missing or bad settings file gives defaults");
        {
            const auto missing = AudioSettings::load (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                                          .getChildFile ("glitter-no-such-file.xml"));
            expect (! missing.listenOnly);
            expectEquals (missing.pluginName, juce::String ("Addictive Keys"));
            expect (missing.deviceStateXml.isEmpty());
            expect (! missing.streamCopy); // stream copy is off by default

            juce::XmlElement wrong ("SOMETHINGELSE");
            expectEquals (AudioSettings::fromXml (wrong).bufferSize, AudioSettings().bufferSize);
        }

        beginTest ("command-line flags");
        {
            juce::StringArray args;
            args.addTokens ("--demo --listen-only --plugin \"Addictive Keys\" --buffer-size 64", true);
            const auto o = AudioOptions::fromCommandLine (args);
            expect (o.listenOnly);
            expectEquals (o.pluginName, juce::String ("Addictive Keys"));
            expectEquals (o.bufferSize, 64);
            expect (! o.showSettings);

            const auto o2 = AudioOptions::fromCommandLine (juce::StringArray { "--plugin=Foo", "--plugin-editor" });
            expectEquals (o2.pluginName, juce::String ("Foo"));
            expect (o2.showPluginEditor);
            expect (! o2.listenOnly);
            expect (o2.streamCopy.isEmpty());

            const auto o3 = AudioOptions::fromCommandLine (juce::StringArray { "--stream-copy", "\"CABLE Input\"" });
            expectEquals (o3.streamCopy, juce::String ("CABLE Input"));
            expectEquals (AudioOptions::fromCommandLine (juce::StringArray { "--stream-copy=off" }).streamCopy, juce::String ("off"));

            const auto o4 = AudioOptions::fromCommandLine (juce::StringArray { "--plugin-folder", "\"D:\\Music\\VST\"", "--plugin", "Foo",
                                                                               "--plugin-folder=E:\\Synths" });
            expectEquals (o4.pluginFolders.size(), 2);
            expectEquals (o4.pluginFolders[0], juce::String ("D:\\Music\\VST"));
            expectEquals (o4.pluginFolders[1], juce::String ("E:\\Synths"));
            expectEquals (o4.pluginName, juce::String ("Foo")); // --plugin-folder isn't --plugin
            expect (o2.pluginFolders.isEmpty());
        }

        beginTest ("plugin folder defaults: standard VST3 folders + extras that exist");
        {
            const auto standard = AudioSettings::getStandardVst3Folders();
            expect (! standard.isEmpty());

            juce::TemporaryFile tempDir;
            const auto existing = tempDir.getFile();
            expect (existing.createDirectory());
            const auto missing = existing.getChildFile ("no-such-folder");

            const auto folders = AudioSettings::makeDefaultPluginFolders (
                standard, { existing.getFullPathName(), missing.getFullPathName(), existing.getFullPathName() + juce::File::getSeparatorString() });

            expectEquals (folders.size(), standard.size() + 1); // missing extra left out, duplicate merged
            for (int i = 0; i < standard.size(); ++i)
                expectEquals (folders[i], standard[i]);
            expectEquals (folders[standard.size()], existing.getFullPathName());
            expect (! folders.contains (missing.getFullPathName()));

           #if JUCE_WINDOWS
            expect (standard[0].endsWithIgnoreCase ("\\Common Files\\VST3"));
            expect (AudioSettings::getExtraDefaultPluginFolderCandidates().contains ("D:\\Music\\VST"));
            expect (AudioSettings::getExtraDefaultPluginFolderCandidates().contains ("D:\\Music\\Ample Sound"));
           #else
            expect (AudioSettings::getExtraDefaultPluginFolderCandidates().isEmpty()); // Linux: just the defaults
           #endif

            // A fresh AudioSettings (and a file without <PLUGINFOLDERS>) uses the defaults.
            expect (AudioSettings().pluginFolders == AudioSettings::getDefaultPluginFolders());
            juce::XmlElement old ("GLITTERAUDIO");
            old.setAttribute ("plugin", "Some Piano");
            expect (AudioSettings::fromXml (old).pluginFolders == AudioSettings::getDefaultPluginFolders());

            juce::StringArray list { "C:\\A" };
            expect (! AudioSettings::addFolderIfMissing (list, "c:\\a\\"));
            expect (! AudioSettings::addFolderIfMissing (list, "  "));
            expect (AudioSettings::addFolderIfMissing (list, "C:\\B"));
            expectEquals (list.size(), 2);
        }

        beginTest ("plugin folder list is saved and restored");
        {
            AudioSettings s;
            s.pluginFolders = { "C:\\Program Files\\Common Files\\VST3", "E:\\My Synths", "/home/me/.vst3" };

            juce::TemporaryFile temp (".xml");
            expect (s.save (temp.getFile()));
            const auto restored = AudioSettings::load (temp.getFile());
            expect (restored.pluginFolders == s.pluginFolders);
            expect (AudioSettings::fromXml (*s.toXml()).pluginFolders == s.pluginFolders);

            // An empty list is the user's choice, not "use the defaults".
            AudioSettings none;
            none.pluginFolders.clear();
            expect (AudioSettings::fromXml (*none.toXml()).pluginFolders.isEmpty());
        }
    }
};

static AudioLaneTests audioLaneTests;
} // namespace glitter
