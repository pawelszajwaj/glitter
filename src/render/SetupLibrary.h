#pragma once

#include <juce_core/juce_core.h>

#include "Setup.h"

#include <vector>

namespace glitter::render
{
/** Every setup the user can pick (V-001): the built-ins first (BuiltInSetups), then the
    user's own *.json files from getUserFolder(), sorted by file name.

    Bad user files (not JSON, not an object, unreadable) are skipped and reported in
    getProblems() (and logged by reload()); they never stop the others from loading.
    Names are unique: a user setup named like an earlier one gets " (2)", " (3)"... added.
    Message thread (or any single thread); logic only.
*/
class SetupLibrary
{
public:
    /** %APPDATA%\Glitter\setups on Windows, ~/.config/Glitter/setups on Linux. */
    static juce::File getUserFolder();

    /** Loads the built-ins and every *.json in `userFolder` (if it exists). Logs problems. */
    void reload (const juce::File& userFolder = getUserFolder());

    /** Reads every *.json in `folder` (sorted by file name) into `out`; one line per bad
        file into `problems`. Never throws. */
    static void loadFolder (const juce::File& folder, std::vector<Setup>& out, juce::StringArray& problems);

    const std::vector<Setup>& getSetups() const noexcept   { return setups; }
    juce::StringArray getNames() const;
    const juce::StringArray& getProblems() const noexcept  { return problems; }

    /** Index of the setup with this name (case-insensitive), or -1. */
    int indexOf (const juce::String& name) const;

    /** The setup with this name, or nullptr. */
    const Setup* find (const juce::String& name) const;

    /** The setup `steps` places after the named one (negative = before), wrapping around.
        From an unknown name, step 1 gives the first setup. nullptr if there are none. */
    const Setup* getRelative (const juce::String& name, int steps) const;

private:
    std::vector<Setup> setups;
    juce::StringArray problems;

    void add (Setup setup);
};
} // namespace glitter::render
