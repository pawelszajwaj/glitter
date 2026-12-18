#include "EditorScript.h"

#include "app/MainComponent.h"
#include "app/SetupEditorComponent.h"

namespace glitter
{
namespace
{
constexpr int stepMs = 400;

double now()
{
    return juce::Time::getMillisecondCounterHiRes() * 0.001;
}

#if JUCE_DEBUG   // V-020: test hooks
/** Hands a key press to the main window's native peer: the same JUCE dispatch as a real key,
    without the keyboard (JUCE reads Shift / Ctrl from the physical keys, so a posted window
    message can't carry them). */
juce::String pressKey (MainComponent& owner, const juce::String& description)
{
    const auto key = juce::KeyPress::createFromDescription (description);
    auto* peer = owner.getPeer();

    if (! key.isValid() || peer == nullptr)
        return "no key '" + description + "'";

    return peer->handleKeyPress (key) ? juce::String() : "key not used";
}

juce::ComboBox* findBox (juce::Component& parent, const juce::String& title)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* box = dynamic_cast<juce::ComboBox*> (child))
            if (box->getTitle() == title)
                return box;

        if (auto* box = findBox (*child, title))
            return box;
    }

    return nullptr;
}

juce::ComboBox* findBox (const juce::String& title)
{
    auto& desktop = juce::Desktop::getInstance();

    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* box = findBox (*desktop.getComponent (i), title))
            return box;

    return nullptr;
}

/** "<list title> = <row>": chooses that row (from 1, headings not counted) as a click would. */
juce::String pickRow (const juce::String& args)
{
    auto* box = findBox (args.upToFirstOccurrenceOf ("=", false, false).trim());
    const auto row = args.fromFirstOccurrenceOf ("=", false, false).getIntValue() - 1;

    if (box == nullptr || ! juce::isPositiveAndBelow (row, box->getNumItems()))
        return "no such list or row";

    juce::Logger::writeToLog ("Editor script: row " + juce::String (row + 1) + " is '" + box->getItemText (row) + "'");
    box->setSelectedItemIndex (row, juce::sendNotificationSync);
    return {};
}

juce::String openList (const juce::String& title)
{
    auto* box = findBox (title);

    if (box == nullptr)
        return "no such list";

    box->showPopup();
    return {};
}
#endif
} // namespace

EditorScript::EditorScript (MainComponent& o, const juce::File& script)
    : owner (o)
{
    if (! script.existsAsFile())
    {
        juce::Logger::writeToLog ("Editor script: " + script.getFullPathName() + " not found");
        return;
    }

    lines.addLines (script.loadFileAsString());
    juce::Logger::writeToLog ("Editor script: " + script.getFullPathName() + ", " + juce::String (lines.size()) + " lines");
    resumeAt = now() + 1.5;   // let the window come up first
    startTimer (stepMs);
}

void EditorScript::timerCallback()
{
    if (now() < resumeAt)
        return;

    while (next < lines.size())
    {
        const auto line = lines[next++].trim();

        if (line.isEmpty() || line.startsWithChar ('#'))
            continue;

        const auto command = line.upToFirstOccurrenceOf (" ", false, false).toLowerCase();
        juce::String error;

        if (command == "wait")
            resumeAt = now() + line.fromFirstOccurrenceOf (" ", false, false).getDoubleValue();
        else if (command == "open")
            owner.openSetupEditor();
        else if (command == "close")
            owner.closeSetupEditor();
        else if (command == "quit")
        {
            juce::Logger::writeToLog ("Editor script: quit");
            stopTimer();
            juce::JUCEApplicationBase::quit();
            return;
        }
       #if JUCE_DEBUG
        else if (command == "key")   // V-020
            error = pressKey (owner, line.fromFirstOccurrenceOf (" ", false, false).trim());
        else if (command == "pick")
            error = pickRow (line.fromFirstOccurrenceOf (" ", false, false));
        else if (command == "list")
            error = openList (line.fromFirstOccurrenceOf (" ", false, false).trim());
       #endif
        else if (auto* editor = owner.getSetupEditor())
            error = editor->runCommand (line);
        else
            error = "the editor is not open";

        juce::Logger::writeToLog ("Editor script: " + line + (error.isEmpty() ? juce::String (" -> ok") : " -> FAILED: " + error));
        return;   // one command per step
    }

    juce::Logger::writeToLog ("Editor script: done");
    stopTimer();
}
} // namespace glitter
