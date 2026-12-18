#pragma once

#include <juce_core/juce_core.h>

#include <utility>

namespace glitter::audio
{
/** Remembers which plugin waits for a scan and which one the last scan did not find, so that a
    missing plugin is looked for once and not over and over (A-008). Message thread. */
class PluginSearch
{
public:
    enum class Attempt
    {
        chosen,     // asked for: at start, by the user, "Load it again"
        afterScan   // the scan it waited for has just finished
    };

    /** The plugin isn't in the cache. True: start a scan, it waits for that. False: a scan has
        already looked for it, so it is missing. */
    bool shouldScanFor (const juce::String& name, Attempt attempt)
    {
        if (attempt == Attempt::afterScan)
        {
            waiting.clear();
            missing = name;
            return false;
        }

        waitForScan (name);
        return true;
    }

    /** The plugin loads when the scan (running or about to start) has finished. */
    void waitForScan (const juce::String& name)
    {
        waiting = name;
        missing.clear();
    }

    /** Any new scan (Rescan, a folder added) is a new chance for a missing plugin. True if that
        made one wait again. */
    bool scanStarting()
    {
        if (missing.isEmpty())
            return false;

        waitForScan (juce::String (missing));
        return true;
    }

    /** The scan has finished: the plugin to load now, or empty. */
    juce::String takeWaiting()                           { return std::exchange (waiting, juce::String()); }

    /** Another plugin was chosen, or the host mode ended. */
    void reset()
    {
        waiting.clear();
        missing.clear();
    }

    const juce::String& getWaiting() const noexcept      { return waiting; }
    const juce::String& getMissing() const noexcept      { return missing; }

private:
    juce::String waiting, missing;
};
} // namespace glitter::audio
