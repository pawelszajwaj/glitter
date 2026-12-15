#pragma once

#include <juce_core/juce_core.h>

namespace glitter
{
/** Settings that come from the command line.

    --demo   play fake notes from DemoNoteSource instead of (later) MIDI input.
*/
struct AppOptions
{
    bool demo = false;

    static AppOptions fromCommandLine (const juce::StringArray& args)
    {
        AppOptions options;
        options.demo = args.contains ("--demo") || args.contains ("-demo");
        return options;
    }
};
} // namespace glitter
