#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include "app/KeyRange.h"

namespace glitter
{
/** Glitter's persistent app settings, stored with juce::ApplicationProperties in the user's
    app-data folder:
      Windows  %APPDATA%\Glitter\Glitter.settings
      Linux    ~/.config/Glitter/Glitter.settings

    Typed accessors for the app shell's own settings (Lane C). Other lanes can keep their own
    values in the same file through getFile() — please prefix keys with the lane's area,
    e.g. "audio.deviceState", "visuals.theme".

    Every setter marks the file dirty; it is written shortly after (and on destruction).
    Message thread only.
*/
class AppSettings
{
public:
    AppSettings();
    ~AppSettings();

    juce::PropertiesFile& getFile();
    juce::File getFileLocation();

    // MIDI input: chosen device; both empty = Auto (first non-virtual device)
    juce::String getMidiInputIdentifier();
    juce::String getMidiInputName();
    void setMidiInput (const juce::String& identifier, const juce::String& name);

    // MIDI thru (C-004): forward everything from the input to an output port
    bool getMidiThruEnabled();
    juce::String getMidiThruIdentifier();
    juce::String getMidiThruName();
    void setMidiThru (bool enabled, const juce::String& identifier, const juce::String& name);

    // Display
    KeyRange getKeyRange();
    void setKeyRange (KeyRange range);

    bool getShowFps();
    void setShowFps (bool show);

    /** Whether the window was fullscreen when last changed; restored at startup. */
    bool getFullscreen();
    void setFullscreen (bool fullscreen);

    // Visuals (V-001): name of the chosen render::Setup; empty = the default
    juce::String getSetupName();                // V-001
    void setSetupName (const juce::String&);    // V-001

    // How sustain-pedal-held notes are drawn: "off", "held" (default) or "lines"
    juce::String getPedalDisplay();
    void setPedalDisplay (const juce::String&);

    /** Writes now if anything changed. */
    void save();

private:
    juce::ApplicationProperties properties;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppSettings)
};
} // namespace glitter
