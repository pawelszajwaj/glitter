#include "MidiDevicePicker.h"

namespace glitter::midi
{
bool MidiDevicePicker::isLikelyVirtual (const juce::String& name)
{
    static const char* const markers[] = {
        "loopback", "loopmidi", "loopbe", "virtual", "diagnostic", "network", "rtpmidi",
        "session", "midi through", "iac driver", "microsoft gs", "wavetable", "teVirtualMIDI"
    };

    for (auto* marker : markers)
        if (name.containsIgnoreCase (marker))
            return true;

    return false;
}

int MidiDevicePicker::findPreferred (const juce::Array<MidiDeviceEntry>& devices,
                                     const juce::String& preferredIdentifier,
                                     const juce::String& preferredName)
{
    if (preferredIdentifier.isNotEmpty())
        for (int i = 0; i < devices.size(); ++i)
            if (devices.getReference (i).identifier == preferredIdentifier)
                return i;

    if (preferredName.isNotEmpty())
        for (int i = 0; i < devices.size(); ++i)
            if (devices.getReference (i).name == preferredName)
                return i;

    return -1;
}

int MidiDevicePicker::pick (const juce::Array<MidiDeviceEntry>& devices,
                            const juce::String& preferredIdentifier,
                            const juce::String& preferredName)
{
    if (const auto preferred = findPreferred (devices, preferredIdentifier, preferredName); preferred >= 0)
        return preferred;

    for (int i = 0; i < devices.size(); ++i)
        if (! isLikelyVirtual (devices.getReference (i).name))
            return i;

    return -1;
}
} // namespace glitter::midi
