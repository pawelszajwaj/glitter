#include "AppSettings.h"

namespace glitter
{
namespace keys
{
const char* const midiInputId    = "midi.inputIdentifier";
const char* const midiInputName  = "midi.inputName";
const char* const midiThruOn     = "midi.thruEnabled";
const char* const midiThruId     = "midi.thruIdentifier";
const char* const midiThruName   = "midi.thruName";
const char* const keyRange       = "display.keyRange";
const char* const showFps        = "display.showFps";
const char* const fullscreen     = "display.fullscreen";
const char* const setupName      = "visuals.setup";   // V-001
const char* const pedalDisplay   = "visuals.pedal";   // off / held / lines
} // namespace keys

AppSettings::AppSettings()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "Glitter";
    options.folderName = "Glitter";
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";
    options.storageFormat = juce::PropertiesFile::storeAsXML;
    options.millisecondsBeforeSaving = 500;
    properties.setStorageParameters (options);
}

AppSettings::~AppSettings()
{
    save();
}

juce::PropertiesFile& AppSettings::getFile()
{
    auto* file = properties.getUserSettings();
    jassert (file != nullptr); // ApplicationProperties always creates one
    return *file;
}

juce::File AppSettings::getFileLocation()
{
    return getFile().getFile();
}

juce::String AppSettings::getMidiInputIdentifier()   { return getFile().getValue (keys::midiInputId); }
juce::String AppSettings::getMidiInputName()         { return getFile().getValue (keys::midiInputName); }

void AppSettings::setMidiInput (const juce::String& identifier, const juce::String& name)
{
    getFile().setValue (keys::midiInputId, identifier);
    getFile().setValue (keys::midiInputName, name);
}

bool AppSettings::getMidiThruEnabled()               { return getFile().getBoolValue (keys::midiThruOn, false); }
juce::String AppSettings::getMidiThruIdentifier()    { return getFile().getValue (keys::midiThruId); }
juce::String AppSettings::getMidiThruName()          { return getFile().getValue (keys::midiThruName); }

void AppSettings::setMidiThru (bool enabled, const juce::String& identifier, const juce::String& name)
{
    getFile().setValue (keys::midiThruOn, enabled);
    getFile().setValue (keys::midiThruId, identifier);
    getFile().setValue (keys::midiThruName, name);
}

KeyRange AppSettings::getKeyRange()        { return KeyRange::fromNumKeys (getFile().getIntValue (keys::keyRange, 88)); }
void AppSettings::setKeyRange (KeyRange r) { getFile().setValue (keys::keyRange, r.numKeys); }

bool AppSettings::getShowFps()             { return getFile().getBoolValue (keys::showFps, false); }
void AppSettings::setShowFps (bool show)   { getFile().setValue (keys::showFps, show); }

bool AppSettings::getFullscreen()          { return getFile().getBoolValue (keys::fullscreen, false); }
void AppSettings::setFullscreen (bool f)   { getFile().setValue (keys::fullscreen, f); }

juce::String AppSettings::getSetupName()              { return getFile().getValue (keys::setupName); }   // V-001
void AppSettings::setSetupName (const juce::String& n) { getFile().setValue (keys::setupName, n); }       // V-001

juce::String AppSettings::getPedalDisplay()              { return getFile().getValue (keys::pedalDisplay, "held"); }
void AppSettings::setPedalDisplay (const juce::String& p) { getFile().setValue (keys::pedalDisplay, p); }

void AppSettings::save()
{
    properties.saveIfNeeded();
}
} // namespace glitter
