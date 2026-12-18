#include "audio/Sq8lPlugin.h"

namespace glitter::audio
{
namespace
{
// How long the message thread may wait for the helper. Normally it answers within a
// millisecond; after one time-out the following commands fail at once (BridgeProcess).
constexpr int commandTimeoutMs = 1500;
constexpr int editorTimeoutMs = 5000;

constexpr int timerMs = 100;
constexpr int ticksUntilHung = 20;          // 2 s of blocks without any output
} // namespace

Sq8lPlugin::Sq8lPlugin (std::unique_ptr<BridgeProcess> startedHelper, const juce::PluginDescription& d)
    : juce::AudioPluginInstance (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo())),
      description (d),
      helper (std::move (startedHelper))
{
    startTimer (timerMs);
}

Sq8lPlugin::~Sq8lPlugin()
{
    stopTimer();
}

//==============================================================================
void Sq8lPlugin::prepareToPlay (double sampleRate, int maxBlockSize)
{
    processing = false;
    const auto numFrames = juce::jlimit (1, static_cast<int> (bridge::maxBlockFrames), maxBlockSize);
    helper->sendPrepare (sampleRate, numFrames, commandTimeoutMs); // if it fails there is silence, and the timer says why

    stream.prepare (static_cast<std::uint32_t> (numFrames), sampleRate);
    setRateAndBufferSizeDetails (sampleRate, numFrames);
    setLatencySamples (static_cast<int> (stream.getLatencyFrames()));
    lastBlocks = lastLate = reportedBlocks = reportedLate = 0;
    ticksWithoutProgress = 0;
    processing = true;
}

void Sq8lPlugin::releaseResources()
{
    if (! processing)
        return;

    processing = false;
    helper->send (bridge::Command::release, commandTimeoutMs);
}

void Sq8lPlugin::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const auto numFrames = buffer.getNumSamples();

    if (buffer.getNumChannels() < 2 || ! processing)
    {
        buffer.clear();
        return;
    }

    stream.beginBlock();

    for (const auto metadata : midi)
        stream.addMidi (static_cast<std::uint32_t> (juce::jmax (0, metadata.samplePosition)), metadata.data, metadata.numBytes);

    if (stream.submit (static_cast<std::uint32_t> (numFrames)))
        helper->signalAudio();

    stream.readOutput (buffer.getWritePointer (0), buffer.getWritePointer (1), static_cast<std::uint32_t> (numFrames));
}

//==============================================================================
void Sq8lPlugin::getStateInformation (juce::MemoryBlock& state)
{
    juce::MemoryBlock current;

    if (helper->send (bridge::Command::getState, commandTimeoutMs, nullptr, 0, &current))
        lastState = std::move (current);

    state = lastState;
}

void Sq8lPlugin::setStateInformation (const void* data, int size)
{
    lastState.replaceAll (data, static_cast<size_t> (size));
    helper->send (bridge::Command::setState, commandTimeoutMs, data, static_cast<size_t> (size));
}

//==============================================================================
bool Sq8lPlugin::showOwnWindow()
{
    helper->allowForeground();
    const bool shown = helper->send (bridge::Command::showEditor, editorTimeoutMs);
    windowWasOpen = isOwnWindowOpen();
    return shown;
}

void Sq8lPlugin::closeOwnWindow()
{
    helper->send (bridge::Command::closeEditor, commandTimeoutMs);
    windowWasOpen = isOwnWindowOpen();
}

juce::String Sq8lPlugin::takeStatistics()
{
    const auto blocks = stream.getBlocks();
    const auto late = stream.getLateBlocks();

    if (! processing || blocks == reportedBlocks)
        return {};

    const auto blockMicros = 1.0e6 * getBlockSize() / getSampleRate();
    const auto text = juce::String (blocks - reportedBlocks) + " blocks, late " + juce::String (late - reportedLate)
                    + " (total " + juce::String (late) + " of " + juce::String (blocks) + ", dropped " + juce::String (stream.getDroppedRequests())
                    + ", waited for " + juce::String (stream.getWaitedBlocks()) + "), slowest answer " + juce::String (stream.takeWorstTurnaroundMicros())
                    + " us of " + juce::String (juce::roundToInt (blockMicros)) + " us";
    reportedBlocks = blocks;
    reportedLate = late;
    return text;
}

void Sq8lPlugin::timerCallback()
{
    juce::String now;

    if (! helper->isRunning())
    {
        now = "SQ8L has stopped (its helper process ended). Glitter keeps running without its sound: load it again.";
    }
    else
    {
        // Hung = blocks are late and the helper's output doesn't move. A short hiccup is only counted.
        const auto blocks = stream.getBlocks();
        const auto late = stream.getLateBlocks();
        const auto completed = helper->getStream().completedFrames.load (std::memory_order_relaxed);
        const bool noProgress = blocks != lastBlocks && late != lastLate && completed == lastCompleted;

        ticksWithoutProgress = noProgress ? ticksWithoutProgress + 1 : 0;
        lastBlocks = blocks;
        lastLate = late;
        lastCompleted = completed;

        if (ticksWithoutProgress >= ticksUntilHung || helper->isStuck())
            now = "SQ8L is not responding. If it doesn't come back, load it again.";
    }

    const bool windowOpen = isOwnWindowOpen();
    const bool changed = now != problem || windowOpen != windowWasOpen;
    problem = now;
    windowWasOpen = windowOpen;

    if (changed && onChange != nullptr)
        onChange(); // last: the engine may react, but must not delete this object from here
}
} // namespace glitter::audio
