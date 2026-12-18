#pragma once

#include "audio/BridgeProcess.h"
#include "audio/HelperHostedPlugin.h"
#include "bridge/BridgeStreamClient.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace glitter::audio
{
/** SQ8L, running in GlitterBridge32.exe, as a normal plugin instance for PluginPlayer and
    AudioEngine (A-007).

    processBlock() only touches shared memory and signals an event; the sound comes one buffer
    later than it would in-process (the hand-off is explained in BridgeStreamClient.h).
    If the helper is late, hung or dead the output is silence.
*/
class Sq8lPlugin final : public juce::AudioPluginInstance,
                         public HelperHostedPlugin,
                         private juce::Timer
{
public:
    Sq8lPlugin (std::unique_ptr<BridgeProcess> startedHelper, const juce::PluginDescription& description);
    ~Sq8lPlugin() override;

    // HelperHostedPlugin
    bool showOwnWindow() override;
    void closeOwnWindow() override;
    bool isOwnWindowOpen() const override           { return helper->isEditorOpen(); }
    juce::String getProblem() const override        { return problem; }
    juce::String takeStatistics() override;

    // juce::AudioPluginInstance
    void fillInPluginDescription (juce::PluginDescription& d) const override    { d = description; }
    const juce::String getName() const override     { return description.name; }
    void prepareToPlay (double sampleRate, int maxBlockSize) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioPluginInstance::processBlock;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int size) override;

    double getTailLengthSeconds() const override    { return 0.0; }
    bool acceptsMidi() const override               { return true; }
    bool producesMidi() const override              { return false; }
    bool hasEditor() const override                 { return false; }   // its window belongs to the helper
    juce::AudioProcessorEditor* createEditor() override                 { return nullptr; }
    int getNumPrograms() override                   { return 1; }       // SQ8L ignores program changes
    int getCurrentProgram() override                { return 0; }
    void setCurrentProgram (int) override           {}
    const juce::String getProgramName (int) override                    { return {}; }
    void changeProgramName (int, const juce::String&) override          {}

private:
    const juce::PluginDescription description;
    std::unique_ptr<BridgeProcess> helper;
    bridge::BridgeStreamClient stream { helper->getStream() };
    bool processing = false;

    juce::MemoryBlock lastState;            // what SQ8L last reported or was given; outlives a crash
    juce::String problem;
    bool windowWasOpen = false;
    std::uint32_t lastBlocks = 0, lastLate = 0, lastCompleted = 0;  // timerCallback()
    int ticksWithoutProgress = 0;
    std::uint32_t reportedBlocks = 0, reportedLate = 0;

    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sq8lPlugin)
};
} // namespace glitter::audio
