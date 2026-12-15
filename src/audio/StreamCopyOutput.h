#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include "audio/StreamCopyBuffer.h"
#include "audio/StreamCopyReader.h"

#include <atomic>
#include <memory>

namespace glitter::audio
{
/** The stream copy's own output device (A-005): a second, output-only device opened next to
    the main (ASIO) one, playing what PluginPlayer writes into getBuffer(). Lets Discord /
    OBS capture Glitter's sound, since ASIO bypasses the Windows audio engine.

    Device type: WASAPI shared mode on Windows (any normal Windows output, e.g. the default
    speakers or "CABLE Input" of a virtual cable), ALSA on Linux.

    The ring buffer is allocated once in the constructor and lives as long as this object,
    so the main audio thread may keep writing into it while this device opens and closes;
    the owner must stop the writer before destroying this object.

    open() / close() / status: message thread.
*/
class StreamCopyOutput final : private juce::AudioIODeviceCallback
{
public:
    StreamCopyOutput();
    ~StreamCopyOutput() override;

    /** Ring buffer size: ~2.7 s at 48 kHz; the reader keeps ~30-40 ms of it filled. */
    static constexpr int bufferFrames = 1 << 17;

    /** Names of the available outputs (rescans). */
    juce::StringArray getDeviceNames();

    /** Name of the system default output, or empty. */
    juce::String getDefaultDeviceName();

    /** Opens and starts a device. `name` empty or "default" = the system default output;
        otherwise an exact name, else the first output whose name contains `name` (case
        ignored). Returns an error message, empty on success. Closes any open device first. */
    juce::String open (const juce::String& name);
    void close();

    bool isOpen() const noexcept                    { return device != nullptr; }
    juce::String getOpenDeviceName() const          { return device != nullptr ? device->getName() : juce::String(); }

    /** e.g. "Windows Audio / CABLE Input (VB-Audio Virtual Cable), 48000 Hz, buffer 480" */
    juce::String getDeviceDescription() const;

    /** True if audio frames were played from the buffer recently (message thread). */
    bool isFlowing();

    /** True once the device reported an error (e.g. unplugged) since it was opened. */
    bool hasDeviceError() const noexcept            { return deviceError.load (std::memory_order_relaxed); }

    StreamCopyBuffer& getBuffer() noexcept          { return buffer; }
    StreamCopyReader& getReader() noexcept          { return reader; }

private:
    StreamCopyBuffer buffer;
    StreamCopyReader reader { buffer };
    std::unique_ptr<juce::AudioIODeviceType> type;
    std::unique_ptr<juce::AudioIODevice> device;

    std::atomic<juce::uint64> framesPlayed { 0 };
    std::atomic<bool> deviceError { false };
    juce::uint64 lastFramesSeen = 0;
    juce::uint32 lastChangeMs = 0;
    bool flowing = false;

    juce::AudioIODeviceType* getType();

    // juce::AudioIODeviceCallback (copy device thread)
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                           int numInputChannels,
                                           float* const* outputChannelData,
                                           int numOutputChannels,
                                           int numSamples,
                                           const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;
    void audioDeviceError (const juce::String& errorMessage) override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StreamCopyOutput)
};
} // namespace glitter::audio
