#pragma once

#include <juce_core/juce_core.h>

namespace glitter::midi
{
/** A MIDI port as the picker sees it (plain copy of juce::MidiDeviceInfo, so this file only
    needs juce_core and can be unit tested). */
struct MidiDeviceEntry
{
    juce::String name;
    juce::String identifier;

    bool operator== (const MidiDeviceEntry& other) const
    {
        return name == other.name && identifier == other.identifier;
    }
};

/** Which MIDI input to open. Pure logic, no devices.

    Rules:
    1. If a device was chosen (identifier and/or name) and it is present, use it: match by
       identifier first, then by name (identifiers can change when the piano is replugged
       into another USB port).
    2. Otherwise ("Auto", or the chosen one is missing) use the first device that does not
       look virtual (loopback, loopMIDI, network, diagnostics ...).
    3. Otherwise nothing (-1): a virtual port is only used when picked explicitly.
*/
struct MidiDevicePicker
{
    static bool isLikelyVirtual (const juce::String& name);

    /** Index into `devices`, or -1. */
    static int pick (const juce::Array<MidiDeviceEntry>& devices,
                     const juce::String& preferredIdentifier,
                     const juce::String& preferredName);

    /** Index of the device matching the preference only (rule 1), or -1. */
    static int findPreferred (const juce::Array<MidiDeviceEntry>& devices,
                              const juce::String& preferredIdentifier,
                              const juce::String& preferredName);
};
} // namespace glitter::midi
