#include "SetupLibrary.h"

#include <algorithm>

namespace glitter::render
{
juce::File SetupLibrary::getUserFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Glitter")
        .getChildFile ("setups");
}

void SetupLibrary::reload (const juce::File& userFolder)
{
    const auto started = juce::Time::getMillisecondCounterHiRes();
    setups.clear();
    files.clear();
    groups.clear();
    problems.clear();
    folder = userFolder;

    for (auto& builtIn : BuiltInSetups::getAllWithGroups())
        add (std::move (builtIn.setup), builtIn.group);

    const auto numBuiltIn = setups.size();

    std::vector<Setup> user;
    std::vector<juce::File> userFiles;
    loadFolder (userFolder, user, problems, &userFiles);

    for (size_t i = 0; i < user.size(); ++i)
        add (std::move (user[i]), SetupGroup::user, userFiles[i]);

    juce::Logger::writeToLog ("Setups: " + juce::String ((int) numBuiltIn) + " built-in, "
                              + juce::String ((int) (setups.size() - numBuiltIn)) + " from "
                              + userFolder.getFullPathName() + " ("
                              + juce::String (juce::Time::getMillisecondCounterHiRes() - started, 1) + " ms)");

    for (const auto& p : problems)
        juce::Logger::writeToLog ("Setups: skipped " + p);
}

void SetupLibrary::loadFolder (const juce::File& dir, std::vector<Setup>& out, juce::StringArray& problemsOut,
                               std::vector<juce::File>* filesOut)
{
    if (! dir.isDirectory())
        return;

    auto found = dir.findChildFiles (juce::File::findFiles, false, "*.json");
    std::sort (found.begin(), found.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileName().compareNatural (b.getFileName()) < 0;
    });

    for (const auto& file : found)
    {
        Setup s;
        const auto result = Setup::loadFrom (file, s);

        if (result.wasOk())
        {
            out.push_back (std::move (s));

            if (filesOut != nullptr)
                filesOut->push_back (file);
        }
        else
            problemsOut.add (file.getFileName() + ": " + result.getErrorMessage());
    }
}

void SetupLibrary::add (Setup setup, SetupGroup group, juce::File file)
{
    if (setup.name.isEmpty())
        setup.name = "Untitled";

    const auto base = setup.name;

    for (int n = 2; indexOf (setup.name) >= 0; ++n)
        setup.name = base + " (" + juce::String (n) + ")";

    setups.push_back (std::move (setup));
    files.push_back (std::move (file));
    groups.push_back (group);
}

juce::StringArray SetupLibrary::getNames() const
{
    juce::StringArray names;

    for (const auto& s : setups)
        names.add (s.name);

    return names;
}

int SetupLibrary::indexOf (const juce::String& name) const
{
    const auto wanted = name.trim();

    for (size_t i = 0; i < setups.size(); ++i)
        if (setups[i].name.equalsIgnoreCase (wanted))
            return (int) i;

    return -1;
}

const Setup* SetupLibrary::find (const juce::String& name) const
{
    const auto i = indexOf (name);
    return i >= 0 ? &setups[static_cast<size_t> (i)] : nullptr;
}

const Setup* SetupLibrary::getRelative (const juce::String& name, int steps) const
{
    if (setups.empty())
        return nullptr;

    const auto count = (int) setups.size();
    auto i = indexOf (name);

    if (i < 0)
        i = steps > 0 ? -1 : 0;   // unknown: +1 gives the first, -1 the last

    const auto next = ((i + steps) % count + count) % count;
    return &setups[static_cast<size_t> (next)];
}

//============================================================================== V-020
juce::String SetupLibrary::getGroupName (SetupGroup group)
{
    switch (group)
    {
        case SetupGroup::featured:        return "Featured";
        case SetupGroup::basic:           return "Basic";
        case SetupGroup::user:            return "My setups";
        case SetupGroup::wadaFavourites:  return "Wada favourites";
        case SetupGroup::wadaTwo:         return "Wada 2 colours";
        case SetupGroup::wadaThree:       return "Wada 3 colours";
        case SetupGroup::wadaFour:        return "Wada 4 colours";
    }

    return {};
}

bool SetupLibrary::isInGroupCycle (SetupGroup group)
{
    return group != SetupGroup::wadaTwo && group != SetupGroup::wadaThree && group != SetupGroup::wadaFour;
}

std::vector<int> SetupLibrary::getGroupMembers (SetupGroup group) const
{
    std::vector<int> members;

    for (size_t i = 0; i < groups.size(); ++i)
        if (groups[i] == group)
            members.push_back ((int) i);

    return members;
}

std::optional<SetupLibrary::GroupPosition> SetupLibrary::getGroupPosition (const juce::String& name) const
{
    const auto i = indexOf (name);

    if (i < 0)
        return std::nullopt;

    const auto group = groups[static_cast<size_t> (i)];
    const auto members = getGroupMembers (group);
    const auto found = std::find (members.begin(), members.end(), i);
    return GroupPosition { group, (int) std::distance (members.begin(), found), (int) members.size() };
}

const Setup* SetupLibrary::getRelativeInGroup (const juce::String& name, int steps) const
{
    const auto position = getGroupPosition (name);

    if (! position.has_value())
        return getRelative (name, steps);

    const auto members = getGroupMembers (position->group);
    const auto next = ((position->index + steps) % position->count + position->count) % position->count;
    return &setups[static_cast<size_t> (members[static_cast<size_t> (next)])];
}

void SetupLibrary::rememberShown (const juce::String& name)
{
    if (const auto i = indexOf (name); i >= 0)
        lastShown[static_cast<size_t> (groups[static_cast<size_t> (i)])] = setups[static_cast<size_t> (i)].name;
}

const Setup* SetupLibrary::getFromNextGroup (const juce::String& name) const
{
    const auto position = getGroupPosition (name);
    size_t start = 0;

    if (position.has_value())
        start = (size_t) std::distance (allGroups.begin(), std::find (allGroups.begin(), allGroups.end(), position->group)) + 1;

    for (size_t step = 0; step < allGroups.size(); ++step)
    {
        const auto group = allGroups[(start + step) % allGroups.size()];

        if (! isInGroupCycle (group))
            continue;

        const auto members = getGroupMembers (group);

        if (members.empty())
            continue;

        const auto remembered = indexOf (lastShown[static_cast<size_t> (group)]);
        const bool stillThere = std::find (members.begin(), members.end(), remembered) != members.end();
        return &setups[static_cast<size_t> (stillThere ? remembered : members.front())];
    }

    return nullptr;
}

//============================================================================== V-006
bool SetupLibrary::isBuiltIn (const juce::String& name) const
{
    return getFile (name) == juce::File();
}

juce::File SetupLibrary::getFile (const juce::String& name) const
{
    const auto i = indexOf (name);
    return i >= 0 ? files[static_cast<size_t> (i)] : juce::File();
}

bool SetupLibrary::isNameTaken (const juce::String& name, const juce::String& except) const
{
    const auto n = name.trim();

    if (n.isEmpty())
        return true;

    return indexOf (n) >= 0 && ! n.equalsIgnoreCase (except.trim());
}

juce::File SetupLibrary::makeNewFile (const juce::File& dir, const juce::String& name)
{
    auto base = juce::File::createLegalFileName (name.trim()).trim();

    if (base.isEmpty() || base.containsOnly ("."))
        base = "Setup";

    auto file = dir.getChildFile (base + ".json");

    for (int n = 2; file.exists(); ++n)
        file = dir.getChildFile (base + " " + juce::String (n) + ".json");

    return file;
}

juce::Result SetupLibrary::saveUserSetup (const Setup& setup)
{
    const auto name = setup.name.trim();

    if (name.isEmpty())
        return juce::Result::fail ("a setup needs a name");

    if (indexOf (name) >= 0 && isBuiltIn (name))
        return juce::Result::fail ("'" + name + "' is a built-in setup; save it under a new name");

    auto file = getFile (name);

    if (file == juce::File())
        file = makeNewFile (folder, name);

    auto toWrite = setup;
    toWrite.name = name;
    const auto result = toWrite.saveTo (file);

    juce::Logger::writeToLog ("Setups: " + juce::String (result.wasOk() ? "saved '" : "could not save '") + name
                              + "' to " + file.getFullPathName());
    reloadFolder();
    return result;
}

juce::Result SetupLibrary::renameUserSetup (const juce::String& oldName, const juce::String& newName)
{
    const auto i = indexOf (oldName);
    const auto name = newName.trim();

    if (i < 0)
        return juce::Result::fail ("no setup named '" + oldName + "'");

    if (isBuiltIn (oldName))
        return juce::Result::fail ("built-in setups can't be renamed; duplicate it instead");

    if (isNameTaken (name, oldName))
        return juce::Result::fail (name.isEmpty() ? "a setup needs a name" : "there already is a setup called '" + name + "'");

    const auto oldFile = files[static_cast<size_t> (i)];
    auto renamed = setups[static_cast<size_t> (i)];
    renamed.name = name;

    // The file follows the name; keep the old file if the new name maps to the same one.
    const auto wantedFile = oldFile.getParentDirectory().getChildFile (juce::File::createLegalFileName (name) + ".json");
    const auto newFile = wantedFile == oldFile ? oldFile : makeNewFile (oldFile.getParentDirectory(), name);
    auto result = renamed.saveTo (newFile);

    if (result.wasOk() && newFile != oldFile && ! oldFile.deleteFile())
        result = juce::Result::fail ("saved as " + newFile.getFileName() + " but could not remove " + oldFile.getFileName());

    juce::Logger::writeToLog ("Setups: renamed '" + oldName + "' to '" + name + "' (" + newFile.getFileName() + ")"
                              + (result.wasOk() ? "" : ": " + result.getErrorMessage()));
    reloadFolder();
    return result;
}

juce::Result SetupLibrary::deleteUserSetup (const juce::String& name, bool toTrash)
{
    if (indexOf (name) < 0)
        return juce::Result::fail ("no setup named '" + name + "'");

    if (isBuiltIn (name))
        return juce::Result::fail ("built-in setups can't be deleted");

    const auto file = getFile (name);
    const bool ok = toTrash ? file.moveToTrash() : file.deleteFile();

    juce::Logger::writeToLog ("Setups: " + juce::String (ok ? "deleted '" : "could not delete '") + name + "' ("
                              + file.getFullPathName() + (toTrash ? ", to the recycle bin)" : ")"));
    reloadFolder();
    return ok ? juce::Result::ok() : juce::Result::fail ("could not delete " + file.getFullPathName());
}
} // namespace glitter::render
