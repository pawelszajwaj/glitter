#include "MidiInputSource.h"

#include "MidiThru.h"

namespace glitter::midi
{
MidiInputSource::MidiInputSource() = default;

MidiInputSource::~MidiInputSource()
{
    stop();
}

juce::Array<MidiDeviceEntry> MidiInputSource::getAvailableDevices()
{
    juce::Array<MidiDeviceEntry> result;

    for (const auto& info : juce::MidiInput::getAvailableDevices())
        result.add ({ info.name, info.identifier });

    return result;
}

void MidiInputSource::setPreferredDevice (const juce::String& identifier, const juce::String& name)
{
    if (identifier == preferredIdentifier && name == preferredName)
        return;

    preferredIdentifier = identifier;
    preferredName = name;

    if (isRunning())
    {
        closeDevice();
        lastFailedIdentifier = {};
        refresh();
    }
}

juce::String MidiInputSource::getName() const
{
    return device != nullptr ? current.name : juce::String ("MIDI input (no device)");
}

bool MidiInputSource::start (NoteSink& newSink)
{
    JUCE_ASSERT_MESSAGE_THREAD

    stop();
    sink = &newSink;
    lastFailedIdentifier = {};

    for (const auto& entry : getAvailableDevices())
        juce::Logger::writeToLog ("MIDI input available: " + entry.name + " [" + entry.identifier + "]"
                                  + (MidiDevicePicker::isLikelyVirtual (entry.name) ? " (virtual)" : ""));

    refresh();
    startTimer (pollIntervalMs);
    return true;
}

void MidiInputSource::stop()
{
    JUCE_ASSERT_MESSAGE_THREAD

    stopTimer();

    if (sink == nullptr)
        return;

    closeDevice();
    sink = nullptr;
}

//==============================================================================
void MidiInputSource::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
{
    // MIDI thread: real-time safe only. `sink` is set before the device starts and cleared
    // only after it has been closed, so it is stable here.
    numReceived.fetch_add (1, std::memory_order_relaxed);

    if (auto* s = sink)
        converter.handle (message, *s, getEventClockSeconds());

    if (auto* t = thruTarget.load (std::memory_order_acquire))
        t->push (message);
}

void MidiInputSource::timerCallback()
{
    refresh();
}

void MidiInputSource::refresh()
{
    if (! isRunning())
        return;

    const auto devices = getAvailableDevices();
    const auto wanted = MidiDevicePicker::pick (devices, preferredIdentifier, preferredName);

    if (device != nullptr)
    {
        const auto stillThere = devices.contains (current);
        // Only the explicitly chosen device replaces an open one (not a reordering in Auto).
        const auto preferred = MidiDevicePicker::findPreferred (devices, preferredIdentifier, preferredName);
        const auto betterOne = preferred >= 0 && ! (devices.getReference (preferred) == current);

        if (stillThere && ! betterOne)
            return;

        juce::Logger::writeToLog ("MIDI: " + current.name + (stillThere ? " -> switching device" : " disappeared"));
        closeDevice();
    }

    if (wanted >= 0)
        openDevice (devices.getReference (wanted));
}

bool MidiInputSource::openDevice (const MidiDeviceEntry& entry)
{
    jassert (device == nullptr && sink != nullptr);

    converter.reset();
    auto opened = juce::MidiInput::openDevice (entry.identifier, this);

    if (opened == nullptr)
    {
        if (lastFailedIdentifier != entry.identifier)
            juce::Logger::writeToLog ("MIDI: could not open " + entry.name);

        lastFailedIdentifier = entry.identifier;
        return false;
    }

    lastFailedIdentifier = {};
    current = entry;
    device = std::move (opened);
    device->start();

    juce::Logger::writeToLog ("MIDI: opened " + entry.name + " [" + entry.identifier + "]");

    if (onConnectionChanged)
        onConnectionChanged();

    return true;
}

void MidiInputSource::closeDevice()
{
    if (device == nullptr)
        return;

    device->stop();
    device = nullptr; // no more callbacks after this: the message thread is the producer now

    if (sink != nullptr)
        converter.releaseAll (*sink, getEventClockSeconds());

    if (auto* t = thruTarget.load())
        t->pushAllNotesOff();

    juce::Logger::writeToLog ("MIDI: closed " + current.name);
    current = {};

    if (onConnectionChanged)
        onConnectionChanged();
}
} // namespace glitter::midi
