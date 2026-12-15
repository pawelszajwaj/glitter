#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "audio/StreamCopyBuffer.h"
#include "core/NoteEventQueue.h"

#include <atomic>

namespace glitter::audio
{
/** The audio device callback: each block it drains the engine's NoteEventQueue into a
    MidiBuffer and runs the hosted instrument plugin, writing its output to the device.

    Real-time rules: the audio callback never locks, allocates or logs. Buffers are sized in
    audioDeviceAboutToStart(); blocks larger than that are processed in chunks.

    setPlugin() may be called only while this callback is NOT registered with an
    AudioDeviceManager (remove it, swap, add it back); that is what makes the plugin pointer
    safe to read on the audio thread without a lock.
*/
class PluginPlayer final : public juce::AudioIODeviceCallback
{
public:
    explicit PluginPlayer (NoteEventQueue& queueToDrain);
    ~PluginPlayer() override;

    /** Message thread, callback not registered. nullptr = silence (events still drained). */
    void setPlugin (juce::AudioPluginInstance* newPlugin);
    juce::AudioPluginInstance* getPlugin() const noexcept   { return plugin; }

    /** Stream copy (A-005): when set, every block's device output (first two channels) is
        also written into this ring buffer; nullptr = off (one atomic load per block). The
        buffer must outlive any block that may still be using it. Any thread. */
    void setStreamCopyBuffer (StreamCopyBuffer* target) noexcept    { streamCopy.store (target, std::memory_order_release); }

    // Metering / debug, any thread.
    float getAndResetPeak() noexcept                    { return peak.exchange (0.0f, std::memory_order_relaxed); }
    int getAndResetMidiEventCount() noexcept            { return midiEvents.exchange (0, std::memory_order_relaxed); }
    int getAndResetStaleCount() noexcept                { return staleEvents.exchange (0, std::memory_order_relaxed); }

    /** NoteOns older than this when the audio thread sees them are dropped (e.g. events
        queued while no device was running), so they don't all sound at once later. */
    static constexpr double staleSeconds = 0.5;

    /** At most this many events go into one block; the rest wait for the next block. */
    static constexpr int maxEventsPerBlock = 512;

    // juce::AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                           int numInputChannels,
                                           float* const* outputChannelData,
                                           int numOutputChannels,
                                           int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

private:
    NoteEventQueue& queue;
    juce::AudioPluginInstance* plugin = nullptr;

    juce::AudioBuffer<float> scratch;   // max(plugin ins, outs) x block size
    juce::MidiBuffer midi;
    int preparedBlockSize = 0;
    bool prepared = false;
    bool needsReset = false;            // send all-notes-off + pedal up on the next block

    std::atomic<StreamCopyBuffer*> streamCopy { nullptr };
    double sampleRate = 0.0;

    std::atomic<float> peak { 0.0f };
    std::atomic<int> midiEvents { 0 };
    std::atomic<int> staleEvents { 0 };

    void fillMidi (int numSamples) noexcept;
    void discardQueue() noexcept;
    void writeStreamCopy (float* const* outputs, int numOutputs, int numSamples) noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginPlayer)
};
} // namespace glitter::audio
