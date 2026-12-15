#include "midi/MidiDevicePicker.h"

namespace glitter::midi
{
class MidiDevicePickerTests final : public juce::UnitTest
{
public:
    MidiDevicePickerTests() : juce::UnitTest ("MidiDevicePicker", "Glitter") {}

    void runTest() override
    {
        const juce::Array<MidiDeviceEntry> devices {
            MidiDeviceEntry { "Default App Loopback (A)", "loop-a" },
            MidiDeviceEntry { "loopMIDI Port", "loopmidi-1" },
            MidiDeviceEntry { "Digital Piano", "usb-piano-1" },
            MidiDeviceEntry { "USB MIDI Interface", "usb-if-1" },
        };

        beginTest ("virtual ports are recognised");
        {
            expect (MidiDevicePicker::isLikelyVirtual ("Default App Loopback (A)"));
            expect (MidiDevicePicker::isLikelyVirtual ("loopMIDI Port"));
            expect (MidiDevicePicker::isLikelyVirtual ("Midi Through Port-0"));
            expect (MidiDevicePicker::isLikelyVirtual ("MIDI 2.0 Diagnostics Loopback"));
            expect (! MidiDevicePicker::isLikelyVirtual ("Digital Piano"));
            expect (! MidiDevicePicker::isLikelyVirtual ("Roland Digital Piano"));
        }

        beginTest ("Auto picks the first non-virtual device");
        {
            expectEquals (MidiDevicePicker::pick (devices, {}, {}), 2);
        }

        beginTest ("the chosen device wins, by identifier then by name");
        {
            expectEquals (MidiDevicePicker::pick (devices, "usb-if-1", "USB MIDI Interface"), 3);
            expectEquals (MidiDevicePicker::pick (devices, "loopmidi-1", {}), 1);       // virtual is fine when chosen
            expectEquals (MidiDevicePicker::pick (devices, "replugged-id", "Digital Piano"), 2);
        }

        beginTest ("missing chosen device falls back to Auto; findPreferred does not");
        {
            expectEquals (MidiDevicePicker::pick (devices, "gone", "Gone Piano"), 2);
            expectEquals (MidiDevicePicker::findPreferred (devices, "gone", "Gone Piano"), -1);
        }

        beginTest ("only virtual devices -> nothing");
        {
            const juce::Array<MidiDeviceEntry> onlyVirtual { MidiDeviceEntry { "loopMIDI Port", "x" } };
            expectEquals (MidiDevicePicker::pick (onlyVirtual, {}, {}), -1);
            expectEquals (MidiDevicePicker::pick ({}, {}, {}), -1);
        }
    }
};

static MidiDevicePickerTests midiDevicePickerTests;
} // namespace glitter::midi
