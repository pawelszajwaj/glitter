#pragma once

#include <juce_core/juce_core.h>

namespace glitter
{
/** Settings that come from the command line.

    --demo       play fake notes from DemoNoteSource instead of MIDI input.
    --settings   open the settings window at startup.
*/
struct AppOptions
{
    bool demo = false;
    bool openSettings = false;

    static AppOptions fromCommandLine (const juce::StringArray& args)
    {
        AppOptions options;
        options.demo = args.contains ("--demo") || args.contains ("-demo");
        options.openSettings = args.contains ("--settings");
        return options;
    }
};
} // namespace glitter
