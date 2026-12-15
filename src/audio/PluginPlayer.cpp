#include "PluginPlayer.h"

#include "NoteMidi.h"

namespace glitter::audio
{
PluginPlayer::PluginPlayer (NoteEventQueue& queueToDrain)
    : queue (queueToDrain)
{
}

PluginPlayer::~PluginPlayer() = default;

void PluginPlayer::setPlugin (juce::AudioPluginInstance* newPlugin)
{
    jassert (! prepared); // must not be registered with a running device
    plugin = newPlugin;
}

void PluginPlayer::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    sampleRate = device->getCurrentSampleRate();
    preparedBlockSize = juce::jmax (1, device->getCurrentBufferSizeSamples());

    if (plugin != nullptr)
    {
        plugin->releaseResources();
        plugin->setNonRealtime (false);
        plugin->prepareToPlay (sampleRate, preparedBlockSize);

        const auto numChannels = juce::jmax (2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels());
        scratch.setSize (numChannels, preparedBlockSize, false, true, false);
    }

    midi.ensureSize (static_cast<size_t> (maxEventsPerBlock + 2) * 16);
    needsReset = true;
    prepared = true;
}

void PluginPlayer::audioDeviceStopped()
{
    prepared = false;

    if (plugin != nullptr)
        plugin->releaseResources();
}

void PluginPlayer::discardQueue() noexcept
{
    NoteEvent event;

    for (int i = 0; i < maxEventsPerBlock && queue.pop (event); ++i)
    {
    }
}

void PluginPlayer::fillMidi (int numSamples) noexcept
{
    midi.clear();

    if (needsReset)
    {
        midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0);
        needsReset = false;
    }

    // Events are placed at the start of the block, in order. (Sample-accurate placement from
    // timestamps is P-001's business.)
    const auto staleBefore = getEventClockSeconds() - staleSeconds;
    int added = 0;
    int stale = 0;
    NoteEvent event;

    while (added < maxEventsPerBlock && queue.pop (event))
    {
        if (event.isNoteOn() && event.timestamp < staleBefore)
        {
            ++stale;
            continue;
        }

        midi.addEvent (toMidiMessage (event), 0);
        ++added;
    }

    juce::ignoreUnused (numSamples);

    if (added > 0)
        midiEvents.fetch_add (added, std::memory_order_relaxed);

    if (stale > 0)
        staleEvents.fetch_add (stale, std::memory_order_relaxed);
}

void PluginPlayer::audioDeviceIOCallbackWithContext (const float* const* /*inputChannelData*/,
                                                     int /*numInputChannels*/,
                                                     float* const* outputChannelData,
                                                     int numOutputChannels,
                                                     int numSamples,
                                                     const juce::AudioIODeviceCallbackContext&)
{
    for (int ch = 0; ch < numOutputChannels; ++ch)
        if (outputChannelData[ch] != nullptr)
            juce::FloatVectorOperations::clear (outputChannelData[ch], numSamples);

    if (plugin == nullptr || ! prepared || plugin->isSuspended())
    {
        discardQueue();
        writeStreamCopy (outputChannelData, numOutputChannels, numSamples); // keeps the copy's clock going
        return;
    }

    const int pluginOuts = plugin->getTotalNumOutputChannels();
    const int numScratch = scratch.getNumChannels();
    float blockPeak = 0.0f;

    for (int start = 0; start < numSamples; start += preparedBlockSize)
    {
        const int chunk = juce::jmin (preparedBlockSize, numSamples - start);

        if (start == 0)
            fillMidi (chunk);
        else
            midi.clear();

        // A view onto the preallocated scratch channels: no allocation (< 32 channels).
        juce::AudioBuffer<float> view (scratch.getArrayOfWritePointers(), numScratch, chunk);
        view.clear();

        plugin->processBlock (view, midi);

        // Plugin's first two outputs -> device's first two outputs (mono plugin -> both).
        for (int ch = 0; ch < juce::jmin (2, numOutputChannels); ++ch)
        {
            auto* dest = outputChannelData[ch];

            if (dest == nullptr || pluginOuts == 0)
                continue;

            const int source = juce::jmin (ch, pluginOuts - 1);
            juce::FloatVectorOperations::copy (dest + start, view.getReadPointer (source), chunk);

            const auto range = juce::FloatVectorOperations::findMinAndMax (dest + start, chunk);
            blockPeak = juce::jmax (blockPeak, std::abs (range.getStart()), std::abs (range.getEnd()));
        }
    }

    writeStreamCopy (outputChannelData, numOutputChannels, numSamples);

    auto previous = peak.load (std::memory_order_relaxed);
    while (blockPeak > previous && ! peak.compare_exchange_weak (previous, blockPeak, std::memory_order_relaxed))
    {
    }
}

void PluginPlayer::writeStreamCopy (float* const* outputs, int numOutputs, int numSamples) noexcept
{
    auto* copy = streamCopy.load (std::memory_order_acquire);

    if (copy == nullptr || sampleRate <= 0.0)
        return;

    copy->setSourceFormat (sampleRate, numSamples);

    const float* left = numOutputs > 0 ? outputs[0] : nullptr;
    const float* right = numOutputs > 1 ? outputs[1] : nullptr;

    if (left == nullptr)
        copy->writeSilence (numSamples);
    else
        copy->write (left, right, numSamples);
}
} // namespace glitter::audio
