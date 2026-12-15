#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include "MidiDevicePicker.h"

#include <array>
#include <atomic>
#include <memory>

namespace glitter::midi
{
/** Optional MIDI thru: forwards what the MIDI input receives to a chosen output port (e.g. a
    virtual port another app listens to, if the piano can't be shared).

    The MIDI callback only calls push(), which copies the bytes of short messages into a
    lock-free FIFO (no locks, no allocation; sysex is not forwarded). While thru is enabled a
    sender thread drains the FIFO every millisecond and writes to the output (or discards if
    no port is open), so a slow driver never blocks the MIDI callback. The output itself is
    swapped under a lock shared only by the sender thread and the message thread.

    configure(): message thread. If the chosen output is missing it is retried
    every couple of seconds.
*/
class MidiThru final : private juce::Timer
{
public:
    MidiThru();
    ~MidiThru() override;

    static juce::Array<MidiDeviceEntry> getAvailableOutputs();

    /** Turns thru on/off and picks the port (identifier first, then name). */
    void configure (bool enabled, const MidiDeviceEntry& output);

    bool isEnabled() const noexcept               { return enabled.load (std::memory_order_relaxed); }
    bool isOpen() const                           { const juce::ScopedLock sl (outputLock); return output != nullptr; }
    MidiDeviceEntry getOpenOutput() const         { const juce::ScopedLock sl (outputLock); return openEntry; }

    /** MIDI thread (the input's single producer). Real-time safe. */
    void push (const juce::MidiMessage& message) noexcept;

    /** Queues sustain-off and all-notes-off on every channel (after the input went away).
        Only from the producer side, i.e. the message thread once the input is closed. */
    void pushAllNotesOff() noexcept;

    int getNumForwarded() const noexcept          { return numForwarded.load (std::memory_order_relaxed); }

private:
    struct ShortMessage
    {
        std::array<juce::uint8, 3> bytes {};
        juce::uint8 size = 0;
    };

    class Sender;

    void timerCallback() override;
    void openOutput();
    void closeOutput();
    void stopSender();
    void pushBytes (const juce::uint8* data, int size) noexcept;
    void sendPending();   // sender thread

    static constexpr int capacity = 1024;
    juce::AbstractFifo fifo { capacity };
    std::array<ShortMessage, capacity> buffer {};

    std::atomic<bool> enabled { false };
    std::atomic<int> numForwarded { 0 };
    MidiDeviceEntry openEntry;                  // guarded by outputLock
    MidiDeviceEntry wantedOutput;
    juce::CriticalSection outputLock;           // sender thread <-> message thread, never the MIDI thread
    std::unique_ptr<juce::MidiOutput> output;   // guarded by outputLock
    std::unique_ptr<Sender> sender;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiThru)
};
} // namespace glitter::midi
