#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include "core/NoteSource.h"
#include "MidiDevicePicker.h"
#include "MidiNoteConverter.h"

#include <atomic>
#include <functional>
#include <memory>

namespace glitter::midi
{
class MidiThru;

/** Live MIDI input as a NoteSource: opens one MIDI input device and pushes its notes and
    sustain pedal into the sink, straight from the MIDI callback.

    Device choice: see MidiDevicePicker (the chosen device if present, else the first
    non-virtual one). While running, a message-thread timer polls the device list: if the open
    device disappears, everything it left held is released (NoteOffs + pedal-up) and the
    source waits; when the device (or, failing that, another suitable one) shows up, it is
    opened again. If the chosen device comes back while a fallback is open, it switches back.

    start() returns true even when no device is present yet: the source is then running and
    waiting for one (hot-plug). isConnected() tells whether a device is actually open.

    All methods: message thread. The MIDI callback does no locking, allocation or logging.
*/
class MidiInputSource final : public NoteSource,
                              private juce::MidiInputCallback,
                              private juce::Timer
{
public:
    MidiInputSource();
    ~MidiInputSource() override;

    /** Currently available MIDI inputs. */
    static juce::Array<MidiDeviceEntry> getAvailableDevices();

    /** The device to use; both empty = Auto. Reopens if running and the choice changes. */
    void setPreferredDevice (const juce::String& identifier, const juce::String& name);
    juce::String getPreferredIdentifier() const    { return preferredIdentifier; }
    juce::String getPreferredName() const          { return preferredName; }

    juce::String getName() const override;
    bool start (NoteSink& sink) override;
    void stop() override;
    bool isRunning() const override               { return sink != nullptr; }

    /** True while a device is open. */
    bool isConnected() const noexcept             { return device != nullptr; }
    MidiDeviceEntry getCurrentDevice() const      { return current; }

    /** Forwards every incoming message to `thru` too (C-004); nullptr to stop. The MidiThru
        must outlive this source or be cleared first. */
    void setThru (MidiThru* thru) noexcept        { thruTarget.store (thru); }

    /** Called on the message thread whenever a device is opened or closed. */
    std::function<void()> onConnectionChanged;

    /** Messages received since construction. Any thread. */
    int getNumMessagesReceived() const noexcept   { return numReceived.load (std::memory_order_relaxed); }

    /** How often the device list is polled while running. */
    static constexpr int pollIntervalMs = 1000;

private:
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void timerCallback() override;

    void refresh();
    bool openDevice (const MidiDeviceEntry& entry);
    void closeDevice();

    NoteSink* sink = nullptr;
    std::unique_ptr<juce::MidiInput> device;
    MidiDeviceEntry current;
    juce::String preferredIdentifier, preferredName;
    juce::String lastFailedIdentifier;   // so a device that refuses to open is logged once
    MidiNoteConverter converter;          // MIDI thread while open, message thread after close
    std::atomic<int> numReceived { 0 };
    std::atomic<MidiThru*> thruTarget { nullptr };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiInputSource)
};
} // namespace glitter::midi
