#pragma once

#include <juce_core/juce_core.h>

#include "BuiltInSetups.h"

#include <array>
#include <optional>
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

    /** Loads the built-ins and every *.json in `userFolder` (if it exists). Logs problems.
        The folder is remembered for reloadFolder() and the user-setup functions below. */
    void reload (const juce::File& userFolder = getUserFolder());

    /** reload() from the folder last used. */
    void reloadFolder()   { reload (folder); }

    /** Reads every *.json in `folder` (sorted by file name) into `out`; one line per bad
        file into `problems`. Never throws. `files`, if given, gets each setup's file. */
    static void loadFolder (const juce::File& folder, std::vector<Setup>& out, juce::StringArray& problems,
                            std::vector<juce::File>* files = nullptr);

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

    //============================================================================== V-020
    // Groups (SetupGroup, BuiltInSetups.h). Setups keep their library order inside a group.

    /** Every group, in the order they are shown and cycled. */
    static constexpr std::array allGroups { SetupGroup::featured, SetupGroup::wadaFavourites, SetupGroup::wadaTwo,
                                            SetupGroup::wadaThree, SetupGroup::wadaFour, SetupGroup::basic, SetupGroup::user };

    /** False for the groups getFromNextGroup() (Ctrl+F6) passes over: the three large Wada
        groups. They are reached from the menu and the lists. V-023 */
    static bool isInGroupCycle (SetupGroup group);

    /** The group's name as the user sees it. */
    static juce::String getGroupName (SetupGroup group);

    /** The library indices of a group's setups; empty if it has none. */
    std::vector<int> getGroupMembers (SetupGroup group) const;

    struct GroupPosition
    {
        SetupGroup group;
        int index;   // in the group, from 0
        int count;   // setups in the group
    };

    /** Where the named setup sits in its group; nullopt for an unknown name. */
    std::optional<GroupPosition> getGroupPosition (const juce::String& name) const;

    /** Like getRelative(), but stays in the named setup's group. Unknown names step through
        the whole library, as in getRelative(). */
    const Setup* getRelativeInGroup (const juce::String& name, int steps) const;

    /** Remembers the named setup as the one last shown in its group, for getFromNextGroup().
        Kept across reloads, not saved. Unknown names are ignored. */
    void rememberShown (const juce::String& name);

    /** From the next group in the cycle (isInGroupCycle()) that has setups, after the named
        setup's: the setup last shown there, or the group's first if there is none (any more). From an unknown name, the
        first such group. nullptr if there are no setups. */
    const Setup* getFromNextGroup (const juce::String& name) const;

    //============================================================================== V-006
    // The user's own setups. Built-ins are never changed or deleted. Each call writes to
    // the folder, then reloads the library (so pointers / indices from before are stale).

    /** The folder of the last reload(). */
    const juce::File& getFolder() const noexcept   { return folder; }

    /** True for a compiled-in setup (or an unknown name); false for a user file. */
    bool isBuiltIn (const juce::String& name) const;

    /** The file a user setup was read from; a null File for built-ins / unknown names. */
    juce::File getFile (const juce::String& name) const;

    /** True if another setup already has this name (case-insensitive), not counting the
        one called `except`. Empty names count as taken. */
    bool isNameTaken (const juce::String& name, const juce::String& except = {}) const;

    /** Writes `setup` as a user setup: over the file of the user setup with the same name,
        or into a new file named after it. Fails for a built-in's name or an empty name. */
    juce::Result saveUserSetup (const Setup& setup);

    /** Renames a user setup (its file follows the new name). Fails for built-ins, unknown
        names and names already taken. */
    juce::Result renameUserSetup (const juce::String& oldName, const juce::String& newName);

    /** Deletes a user setup's file: to the recycle bin by default. Fails for built-ins. */
    juce::Result deleteUserSetup (const juce::String& name, bool toTrash = true);

    /** A file in `folder` for a setup called `name` that doesn't exist yet: the name made
        safe for a file name, plus " 2", " 3"... if needed. */
    static juce::File makeNewFile (const juce::File& folder, const juce::String& name);

private:
    std::vector<Setup> setups;
    std::vector<juce::File> files;   // per setup; null File for built-ins
    std::vector<SetupGroup> groups;  // per setup (V-020)
    std::array<juce::String, allGroups.size()> lastShown;   // per SetupGroup value (V-020)
    juce::StringArray problems;
    juce::File folder;

    void add (Setup setup, SetupGroup group, juce::File file = {});
};
} // namespace glitter::render
