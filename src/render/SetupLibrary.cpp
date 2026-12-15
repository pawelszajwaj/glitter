#include "SetupLibrary.h"

#include "BuiltInSetups.h"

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
    setups.clear();
    problems.clear();

    for (auto& s : BuiltInSetups::getAll())
        add (std::move (s));

    const auto numBuiltIn = setups.size();

    std::vector<Setup> user;
    loadFolder (userFolder, user, problems);

    for (auto& s : user)
        add (std::move (s));

    juce::Logger::writeToLog ("Setups: " + juce::String ((int) numBuiltIn) + " built-in, "
                              + juce::String ((int) (setups.size() - numBuiltIn)) + " from "
                              + userFolder.getFullPathName());

    for (const auto& p : problems)
        juce::Logger::writeToLog ("Setups: skipped " + p);
}

void SetupLibrary::loadFolder (const juce::File& folder, std::vector<Setup>& out, juce::StringArray& problemsOut)
{
    if (! folder.isDirectory())
        return;

    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.json");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileName().compareNatural (b.getFileName()) < 0;
    });

    for (const auto& file : files)
    {
        Setup s;
        const auto result = Setup::loadFrom (file, s);

        if (result.wasOk())
            out.push_back (std::move (s));
        else
            problemsOut.add (file.getFileName() + ": " + result.getErrorMessage());
    }
}

void SetupLibrary::add (Setup setup)
{
    if (setup.name.isEmpty())
        setup.name = "Untitled";

    const auto base = setup.name;

    for (int n = 2; indexOf (setup.name) >= 0; ++n)
        setup.name = base + " (" + juce::String (n) + ")";

    setups.push_back (std::move (setup));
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
    for (size_t i = 0; i < setups.size(); ++i)
        if (setups[i].name.equalsIgnoreCase (name.trim()))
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
} // namespace glitter::render
