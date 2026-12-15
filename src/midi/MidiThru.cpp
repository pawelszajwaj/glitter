#include "MidiThru.h"

namespace glitter::midi
{
class MidiThru::Sender final : public juce::Thread
{
public:
    explicit Sender (MidiThru& t) : juce::Thread ("Glitter MIDI thru"), thru (t) {}

    void run() override
    {
        while (! threadShouldExit())
        {
            thru.sendPending();
            wait (1);
        }

        thru.sendPending();
    }

private:
    MidiThru& thru;
};

//==============================================================================
MidiThru::MidiThru() = default;

MidiThru::~MidiThru()
{
    stopTimer();
    enabled.store (false);
    stopSender();
    closeOutput();
}

juce::Array<MidiDeviceEntry> MidiThru::getAvailableOutputs()
{
    juce::Array<MidiDeviceEntry> result;

    for (const auto& info : juce::MidiOutput::getAvailableDevices())
        result.add ({ info.name, info.identifier });

    return result;
}

void MidiThru::configure (bool shouldBeEnabled, const MidiDeviceEntry& newOutput)
{
    JUCE_ASSERT_MESSAGE_THREAD

    const auto changed = ! (newOutput == wantedOutput) || shouldBeEnabled != isEnabled();
    wantedOutput = newOutput;

    if (! changed)
        return;

    enabled.store (false);
    stopSender();
    closeOutput();

    if (shouldBeEnabled && (wantedOutput.identifier.isNotEmpty() || wantedOutput.name.isNotEmpty()))
    {
        openOutput();
        sender = std::make_unique<Sender> (*this);
        sender->startThread (juce::Thread::Priority::high);
        enabled.store (true);
        startTimer (2000);
    }
    else
    {
        stopTimer();
    }
}

void MidiThru::timerCallback()
{
    // Reopen a missing port, or let go of one that disappeared.
    const auto outputs = getAvailableOutputs();
    const auto current = getOpenOutput();

    if (isOpen() && ! outputs.contains (current))
    {
        juce::Logger::writeToLog ("MIDI thru: " + current.name + " disappeared");
        closeOutput();
    }

    if (! isOpen())
        openOutput();
}

void MidiThru::openOutput()
{
    const auto outputs = getAvailableOutputs();
    const auto index = MidiDevicePicker::findPreferred (outputs, wantedOutput.identifier, wantedOutput.name);

    if (index < 0)
        return;

    const auto entry = outputs.getReference (index);
    auto opened = juce::MidiOutput::openDevice (entry.identifier);

    if (opened == nullptr)
        return;

    juce::Logger::writeToLog ("MIDI thru: sending to " + entry.name);

    const juce::ScopedLock sl (outputLock);
    output = std::move (opened);
    openEntry = entry;
}

void MidiThru::closeOutput()
{
    std::unique_ptr<juce::MidiOutput> old;

    {
        const juce::ScopedLock sl (outputLock);
        old = std::move (output);
        openEntry = {};
    }
}

void MidiThru::stopSender()
{
    if (sender != nullptr)
    {
        sender->stopThread (1000);
        sender = nullptr;
    }
}

//==============================================================================
void MidiThru::push (const juce::MidiMessage& message) noexcept
{
    if (! enabled.load (std::memory_order_relaxed) || message.isSysEx())
        return;

    pushBytes (message.getRawData(), message.getRawDataSize());
}

void MidiThru::pushAllNotesOff() noexcept
{
    if (! enabled.load (std::memory_order_relaxed))
        return;

    for (int channel = 0; channel < 16; ++channel)
    {
        const juce::uint8 sustainOff[] = { (juce::uint8) (0xb0 | channel), 64, 0 };
        const juce::uint8 allNotesOff[] = { (juce::uint8) (0xb0 | channel), 123, 0 };
        pushBytes (sustainOff, 3);
        pushBytes (allNotesOff, 3);
    }
}

void MidiThru::pushBytes (const juce::uint8* data, int size) noexcept
{
    if (size <= 0 || size > 3)
        return;

    const auto scope = fifo.write (1);

    if (scope.blockSize1 + scope.blockSize2 == 0)
        return; // full: drop

    auto& slot = buffer[(size_t) (scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2)];
    std::copy (data, data + size, slot.bytes.begin());
    slot.size = (juce::uint8) size;
}

void MidiThru::sendPending()
{
    // Sender thread: the FIFO's only consumer. Without an open port, queued messages are
    // discarded so nothing stale is sent once a port opens.
    const auto ready = fifo.getNumReady();

    if (ready == 0)
        return;

    const juce::ScopedLock sl (outputLock);
    const auto scope = fifo.read (ready);

    auto sendRange = [this] (int start, int count)
    {
        for (int i = start; i < start + count; ++i)
        {
            const auto& m = buffer[(size_t) i];

            if (output != nullptr)
            {
                output->sendMessageNow (juce::MidiMessage (m.bytes.data(), (int) m.size));
                numForwarded.fetch_add (1, std::memory_order_relaxed);
            }
        }
    };

    sendRange (scope.startIndex1, scope.blockSize1);
    sendRange (scope.startIndex2, scope.blockSize2);
}
} // namespace glitter::midi
