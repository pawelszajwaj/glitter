#pragma once

#include <juce_core/juce_core.h>

#include <functional>

namespace glitter::audio
{
/** What AudioEngine needs to know about an instrument that runs in a helper process (A-007),
    besides being a juce::AudioPluginInstance. The helper shows the plugin's window itself, and
    it can fail while Glitter keeps running. Message thread only. */
class HelperHostedPlugin
{
public:
    virtual ~HelperHostedPlugin() = default;

    virtual bool showOwnWindow() = 0;
    virtual void closeOwnWindow() = 0;
    virtual bool isOwnWindowOpen() const = 0;

    /** Empty while all is well, else what happened, for the user. */
    virtual juce::String getProblem() const = 0;

    /** Statistics since the last call, for the debug log; empty if not playing. */
    virtual juce::String takeStatistics() = 0;

    /** Called when the problem or the window's open state has changed by itself. */
    std::function<void()> onChange;
};
} // namespace glitter::audio
