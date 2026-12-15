#pragma once

#include <juce_core/juce_core.h>

namespace glitter
{
/** Settings that come from the command line.

    --demo       play fake notes from DemoNoteSource instead of MIDI input.
    --settings   open the settings window at startup.
    --setup <name>  start with this visual setup (not saved as the choice). // V-001
*/
struct AppOptions
{
    bool demo = false;
    bool openSettings = false;
    juce::String setupName;   // V-001: --setup <name> or --setup=<name>; empty = the saved one

    static AppOptions fromCommandLine (const juce::StringArray& args)
    {
        AppOptions options;
        options.demo = args.contains ("--demo") || args.contains ("-demo");
        options.openSettings = args.contains ("--settings");

        for (int i = 0; i < args.size(); ++i)   // V-001
        {
            if (args[i] == "--setup" && i + 1 < args.size())
                options.setupName = args[i + 1].unquoted().trim();
            else if (args[i].startsWith ("--setup="))
                options.setupName = args[i].fromFirstOccurrenceOf ("=", false, false).unquoted().trim();
        }

        return options;
    }
};
} // namespace glitter
