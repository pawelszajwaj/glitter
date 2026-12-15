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
