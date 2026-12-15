#include "StreamCopyOutput.h"

namespace glitter::audio
{
StreamCopyOutput::StreamCopyOutput()
{
    buffer.allocate (bufferFrames);
}

StreamCopyOutput::~StreamCopyOutput()
{
    close();
}

juce::AudioIODeviceType* StreamCopyOutput::getType()
{
    if (type == nullptr)
    {
       #if JUCE_WINDOWS
        type.reset (juce::AudioIODeviceType::createAudioIODeviceType_WASAPI (juce::WASAPIDeviceMode::shared));
       #elif JUCE_LINUX || JUCE_BSD
        type.reset (juce::AudioIODeviceType::createAudioIODeviceType_ALSA());
       #endif

        if (type != nullptr)
            type->scanForDevices();
    }

    return type.get();
}

juce::StringArray StreamCopyOutput::getDeviceNames()
{
    auto* t = getType();

    if (t == nullptr)
        return {};

    if (device == nullptr)
        t->scanForDevices(); // pick up a virtual cable installed since the last scan

    return t->getDeviceNames (false);
}

juce::String StreamCopyOutput::getDefaultDeviceName()
{
    auto* t = getType();

    if (t == nullptr)
        return {};

    const auto names = t->getDeviceNames (false);
    return names[juce::jmax (0, t->getDefaultDeviceIndex (false))];
}

juce::String StreamCopyOutput::open (const juce::String& wanted)
{
    close();

    auto* t = getType();

    if (t == nullptr)
        return "no output device type for the stream copy on this platform";

    t->scanForDevices();
    const auto names = t->getDeviceNames (false);
    juce::String name;

    if (wanted.isEmpty() || wanted.equalsIgnoreCase ("default"))
    {
        name = getDefaultDeviceName();
    }
    else
    {
        for (const auto& n : names)
            if (n.equalsIgnoreCase (wanted))
                name = n;

        if (name.isEmpty())
            for (const auto& n : names)
                if (name.isEmpty() && n.containsIgnoreCase (wanted))
                    name = n;
    }

    if (name.isEmpty())
        return "output \"" + wanted + "\" not found";

    std::unique_ptr<juce::AudioIODevice> newDevice (t->createDevice (name, {}));

    if (newDevice == nullptr)
        return "could not create \"" + name + "\"";

    juce::BigInteger outputs;
    outputs.setRange (0, juce::jlimit (1, 2, newDevice->getOutputChannelNames().size()), true);

    // Default sample rate and buffer size: the shared-mode mix format, no conversion.
    const auto error = newDevice->open ({}, outputs, 0.0, 0);

    if (error.isNotEmpty() || ! newDevice->isOpen())
        return "could not open \"" + name + "\": " + (error.isNotEmpty() ? error : juce::String ("device refused"))
             + " (it may be in use exclusively, e.g. by ASIO)";

    deviceError.store (false, std::memory_order_relaxed);
    flowing = false;
    lastFramesSeen = framesPlayed.load (std::memory_order_relaxed);
    lastChangeMs = juce::Time::getMillisecondCounter();

    device = std::move (newDevice);
    device->start (this);
    return {};
}

void StreamCopyOutput::close()
{
    if (device == nullptr)
        return;

    device->stop();
    device->close();
    device = nullptr;
    flowing = false;
}

juce::String StreamCopyOutput::getDeviceDescription() const
{
    if (device == nullptr)
        return {};

    return device->getTypeName() + " / " + device->getName()
         + ", " + juce::String (device->getCurrentSampleRate(), 0) + " Hz"
         + ", buffer " + juce::String (device->getCurrentBufferSizeSamples());
}

bool StreamCopyOutput::isFlowing()
{
    const auto now = juce::Time::getMillisecondCounter();
    const auto frames = framesPlayed.load (std::memory_order_relaxed);

    if (frames != lastFramesSeen)
    {
        lastFramesSeen = frames;
        lastChangeMs = now;
        flowing = true;
    }
    else if (now - lastChangeMs > 300)
    {
        flowing = false;
    }

    return device != nullptr && flowing;
}

//==============================================================================
void StreamCopyOutput::audioDeviceAboutToStart (juce::AudioIODevice* d)
{
    reader.prepare (d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples());
}

void StreamCopyOutput::audioDeviceStopped()
{
}

void StreamCopyOutput::audioDeviceError (const juce::String&)
{
    deviceError.store (true, std::memory_order_relaxed);
}

void StreamCopyOutput::audioDeviceIOCallbackWithContext (const float* const*, int,
                                                         float* const* outputChannelData,
                                                         int numOutputChannels,
                                                         int numSamples,
                                                         const juce::AudioIODeviceCallbackContext&)
{
    reader.process (outputChannelData, numOutputChannels, numSamples);

    if (reader.isRunning())
        framesPlayed.fetch_add (static_cast<juce::uint64> (numSamples), std::memory_order_relaxed);
}
} // namespace glitter::audio
