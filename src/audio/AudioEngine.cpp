#include "AudioEngine.h"

#include "audio/AudioSettingsComponent.h"
#include "audio/PluginEditorWindow.h"

namespace glitter::audio
{
namespace
{
constexpr int numOutputChannels = 2;

#if JUCE_WINDOWS
constexpr auto preferredDeviceName = "Focusrite USB ASIO";
#else
constexpr auto preferredDeviceName = "";
#endif

juce::File getPluginCacheFile()      { return AudioSettings::getSettingsFolder().getChildFile ("plugins.xml"); }
juce::File getScanCrashFile()        { return AudioSettings::getSettingsFolder().getChildFile ("plugin-scan-crashed.txt"); }

void log (const juce::String& message)
{
    juce::Logger::writeToLog ("audio: " + message);
}
} // namespace

AudioEngine::AudioEngine()
{
    formatManager.addFormat (std::make_unique<juce::VST3PluginFormat>());
}

AudioEngine::~AudioEngine()
{
    shutdown();
}

bool AudioEngine::push (const NoteEvent& event) noexcept
{
    if (! active.load (std::memory_order_relaxed))
        return true; // listen-only: nobody to play it, not a drop

    return queue.push (event);
}

//==============================================================================
void AudioEngine::start (const AudioOptions& opts)
{
    JUCE_ASSERT_MESSAGE_THREAD
    jassert (! started);

    options = opts;
    settings = AudioSettings::load (AudioSettings::getDefaultFile());
    started = true;

    if (options.pluginName.isNotEmpty())
        settings.pluginName = options.pluginName;

    if (options.bufferSize > 0)
        settings.bufferSize = options.bufferSize;

    log ("settings " + AudioSettings::getDefaultFile().getFullPathName()
         + ", plugin \"" + settings.pluginName + "\", buffer " + juce::String (settings.bufferSize)
         + (settings.listenOnly ? ", listen-only (saved)" : "")
         + (options.listenOnly ? ", listen-only (--listen-only)" : "")
         + ", stream copy " + (isStreamCopyOn() ? "on (" + (getStreamCopyDeviceChoice().isEmpty() ? juce::String ("default output")
                                                                                                  : "\"" + getStreamCopyDeviceChoice() + "\"") + ")"
                                                : juce::String ("off"))
         + (options.streamCopy.isNotEmpty() ? " (--stream-copy)" : ""));

    // Open the device and load the plugin after the window is up.
    triggerAsyncUpdate();
}

void AudioEngine::handleAsyncUpdate()
{
    if (! started)
        return;

    if (options.listenOnly || settings.listenOnly)
        log ("listen-only: no audio device opened, no plugin loaded");
    else
        startHostMode();

    if (options.showSettings)
        showSettingsDialog();

    if (options.showPluginEditor)
        showPluginEditor();

   #if JUCE_DEBUG
    startTimer (1000); // peak / MIDI-count log while notes play
   #endif

    sendChangeMessage();
}

void AudioEngine::shutdown()
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (! started)
        return;

    cancelPendingUpdate();
    stopTimer();

    settingsDialog = nullptr;

    stopHostMode(); // stores plugin + device state first
    saveSettings();
    started = false;
    log ("shut down");
}

//==============================================================================
void AudioEngine::startHostMode()
{
    if (deviceOpen)
        return;

    if (! openDevice())
        return;

    active.store (true, std::memory_order_relaxed);

    if (options.rescanPlugins)
    {
        options.rescanPlugins = false;
        rescanPlugins();
    }

    const auto error = loadPlugin (settings.pluginName);

    if (error.isNotEmpty())
        log ("plugin: " + error);

    applyStreamCopy();
}

void AudioEngine::stopHostMode()
{
    active.store (false, std::memory_order_relaxed);
    closeStreamCopy();
    storeDeviceState();
    unloadPlugin();
    closeDevice();
}

void AudioEngine::setListenOnly (bool shouldBeListenOnly)
{
    JUCE_ASSERT_MESSAGE_THREAD

    settings.listenOnly = shouldBeListenOnly;
    options.listenOnly = false; // an explicit choice replaces the command-line override

    if (shouldBeListenOnly)
    {
        stopHostMode();
        log ("listen-only on: audio device closed");
    }
    else
    {
        log ("listen-only off: opening audio device");
        startHostMode();
    }

    saveSettings();
    sendChangeMessage();
}

//==============================================================================
bool AudioEngine::openDevice()
{
    std::unique_ptr<juce::XmlElement> savedState;

    if (settings.deviceStateXml.isNotEmpty())
        savedState = juce::parseXML (settings.deviceStateXml);

    // Saved state wins; without one, prefer the Focusrite ASIO driver (falls back to the
    // first device type with devices, WASAPI on Windows, if it isn't there).
    deviceError = deviceManager.initialise (0, numOutputChannels, savedState.get(), true, preferredDeviceName);

    if (deviceError.isEmpty() && deviceManager.getCurrentAudioDevice() != nullptr)
    {
        auto setup = deviceManager.getAudioDeviceSetup();
        const bool forceBufferSize = savedState == nullptr || options.bufferSize > 0;

        if (forceBufferSize && settings.bufferSize > 0 && setup.bufferSize != settings.bufferSize)
        {
            setup.bufferSize = settings.bufferSize;
            const auto error = deviceManager.setAudioDeviceSetup (setup, true);

            if (error.isNotEmpty())
                log ("buffer size " + juce::String (settings.bufferSize) + " refused: " + error);
        }
    }

    auto* device = deviceManager.getCurrentAudioDevice();

    if (device == nullptr)
    {
        if (deviceError.isEmpty())
            deviceError = "no audio output device found";

        log ("device: " + deviceError);
        return false;
    }

    deviceOpen = true;
    deviceManager.addChangeListener (this);
    deviceManager.addAudioCallback (&player);
    storeDeviceState();
    log ("device: " + getDeviceDescription());
    return true;
}

void AudioEngine::closeDevice()
{
    if (! deviceOpen)
        return;

    deviceManager.removeAudioCallback (&player);
    deviceManager.removeChangeListener (this);
    deviceManager.closeAudioDevice();
    deviceOpen = false;
    log ("device closed");
}

juce::String AudioEngine::getDeviceDescription() const
{
    if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        return device->getTypeName() + " / " + device->getName()
             + ", " + juce::String (device->getCurrentSampleRate(), 0) + " Hz"
             + ", buffer " + juce::String (device->getCurrentBufferSizeSamples())
             + ", output latency " + juce::String (device->getOutputLatencyInSamples()) + " samples";
    }

    if (isListenOnly())
        return "listen-only (no audio device)";

    return deviceError.isNotEmpty() ? deviceError : juce::String ("no audio device");
}

void AudioEngine::setBufferSize (int samples)
{
    JUCE_ASSERT_MESSAGE_THREAD

    settings.bufferSize = samples;

    if (deviceOpen)
    {
        auto setup = deviceManager.getAudioDeviceSetup();
        setup.bufferSize = samples;
        const auto error = deviceManager.setAudioDeviceSetup (setup, true);

        if (error.isNotEmpty())
            log ("buffer size " + juce::String (samples) + " refused: " + error);
    }

    saveSettings();
}

void AudioEngine::storeDeviceState()
{
    if (! deviceOpen)
        return;

    if (auto xml = deviceManager.createStateXml())
        settings.deviceStateXml = xml->toString (juce::XmlElement::TextFormat().singleLine().withoutHeader());

    if (auto* device = deviceManager.getCurrentAudioDevice())
        settings.bufferSize = device->getCurrentBufferSizeSamples();
}

void AudioEngine::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // The device changed (settings component, driver reset, unplug...).
    storeDeviceState();
    saveSettings();
    log ("device: " + getDeviceDescription());
    sendChangeMessage();
}

//==============================================================================
StreamCopyOutput& AudioEngine::getStreamCopyOutput()
{
    if (streamCopy == nullptr)
        streamCopy = std::make_unique<StreamCopyOutput>();

    return *streamCopy;
}

bool AudioEngine::isStreamCopyOn() const
{
    if (options.streamCopy.isNotEmpty())
        return ! options.streamCopy.equalsIgnoreCase ("off");

    return settings.streamCopy;
}

juce::String AudioEngine::getStreamCopyDeviceChoice() const
{
    if (options.streamCopy.isNotEmpty() && ! options.streamCopy.equalsIgnoreCase ("off"))
        return options.streamCopy.equalsIgnoreCase ("default") ? juce::String() : options.streamCopy;

    return settings.streamCopyDevice;
}

void AudioEngine::setStreamCopy (bool shouldBeOn, const juce::String& deviceName)
{
    JUCE_ASSERT_MESSAGE_THREAD

    settings.streamCopy = shouldBeOn;
    settings.streamCopyDevice = deviceName.equalsIgnoreCase ("default") ? juce::String() : deviceName;
    options.streamCopy.clear(); // an explicit choice replaces the command-line override

    applyStreamCopy();
    saveSettings();
    sendChangeMessage();
}

void AudioEngine::setStreamCopyGain (float gain)
{
    JUCE_ASSERT_MESSAGE_THREAD

    settings.streamCopyGain = juce::jlimit (0.0f, 1.0f, gain);

    if (streamCopy != nullptr)
        streamCopy->getReader().setGain (settings.streamCopyGain);

    saveSettings();
}

juce::StringArray AudioEngine::getStreamCopyDeviceNames()
{
    return getStreamCopyOutput().getDeviceNames();
}

void AudioEngine::applyStreamCopy()
{
    if (! deviceOpen || ! isStreamCopyOn())
    {
        closeStreamCopy();
        return;
    }

    auto& output = getStreamCopyOutput();
    const auto choice = getStreamCopyDeviceChoice();

    // Already on the right device?
    if (output.isOpen() && streamCopyError.isEmpty()
        && (choice.isEmpty() ? output.getOpenDeviceName() == output.getDefaultDeviceName()
                             : output.getOpenDeviceName().containsIgnoreCase (choice)))
        return;

    player.setStreamCopyBuffer (nullptr);
    output.getReader().setGain (settings.streamCopyGain);
    streamCopyError = output.open (choice);

    if (streamCopyError.isNotEmpty())
    {
        log ("stream copy: " + streamCopyError + "; outputs available: " + output.getDeviceNames().joinIntoString (", "));
        return;
    }

    player.setStreamCopyBuffer (&output.getBuffer());
    log ("stream copy: opened " + output.getDeviceDescription() + "; main device unchanged: " + getDeviceDescription());
}

void AudioEngine::closeStreamCopy()
{
    streamCopyError.clear();
    player.setStreamCopyBuffer (nullptr); // the buffer itself lives on, so a block in flight is safe

    if (streamCopy != nullptr && streamCopy->isOpen())
    {
        streamCopy->close();
        log ("stream copy: closed");
    }
}

juce::String AudioEngine::getStreamCopyStatus()
{
    if (! isStreamCopyOn())
        return "Off";

    if (isListenOnly())
        return "Listen-only mode: no plugin output to copy (stream copy does nothing)";

    if (! deviceOpen)
        return "Main audio device is not open";

    if (streamCopyError.isNotEmpty())
        return "Error: " + streamCopyError;

    if (streamCopy == nullptr || ! streamCopy->isOpen())
        return "Not open";

    auto& output = *streamCopy;
    juce::String state;

    if (output.hasDeviceError())
        state = "device error (unplugged?)";
    else if (output.isFlowing())
        state = "audio flowing, " + juce::String (juce::roundToInt (output.getReader().getFillMs())) + " ms buffered";
    else
        state = "waiting for audio";

    return output.getDeviceDescription() + " - " + state;
}

//==============================================================================
juce::AudioPluginFormat* AudioEngine::getVst3Format() const
{
    return formatManager.getNumFormats() > 0 ? formatManager.getFormat (0) : nullptr;
}

void AudioEngine::loadPluginCache()
{
    if (knownPlugins.getNumTypes() > 0)
        return;

    if (auto xml = juce::parseXML (getPluginCacheFile()))
        knownPlugins.recreateFromXml (*xml);
}

void AudioEngine::savePluginCache() const
{
    if (auto xml = knownPlugins.createXml())
    {
        getPluginCacheFile().getParentDirectory().createDirectory();
        xml->writeTo (getPluginCacheFile());
    }
}

std::unique_ptr<juce::PluginDescription> AudioEngine::findPlugin (const juce::String& name) const
{
    const auto types = knownPlugins.getTypes();

    for (const auto& type : types)
        if (type.isInstrument && type.name.equalsIgnoreCase (name))
            return std::make_unique<juce::PluginDescription> (type);

    for (const auto& type : types)
        if (type.name.equalsIgnoreCase (name))
            return std::make_unique<juce::PluginDescription> (type);

    return nullptr;
}

void AudioEngine::scanForPlugin (const juce::String& name)
{
    auto* format = getVst3Format();

    if (format == nullptr)
        return;

    // Quick path: a bundle/file named after the plugin, e.g. "Addictive Keys.vst3".
    const auto paths = format->getDefaultLocationsToSearch();

    for (int i = 0; i < paths.getNumPaths(); ++i)
    {
        const auto candidate = paths[i].getChildFile (name + ".vst3");

        if (candidate.exists())
        {
            juce::OwnedArray<juce::PluginDescription> found;
            log ("scanning " + candidate.getFullPathName());
            knownPlugins.scanAndAddFile (candidate.getFullPathName(), false, found, *format);
        }
    }

    if (findPlugin (name) == nullptr)
        rescanPlugins();
    else
        savePluginCache();
}

void AudioEngine::rescanPlugins()
{
    JUCE_ASSERT_MESSAGE_THREAD

    auto* format = getVst3Format();

    if (format == nullptr)
        return;

    const auto paths = format->getDefaultLocationsToSearch();
    log ("scanning all VST3 plugins in " + paths.toString());

    juce::PluginDirectoryScanner scanner (knownPlugins, *format, paths, true, getScanCrashFile(), false);
    juce::String current;

    while (scanner.scanNextFile (true, current))
    {
    }

    for (const auto& failed : scanner.getFailedFiles())
        log ("could not scan " + failed);

    savePluginCache();
    log ("scan done: " + juce::String (knownPlugins.getNumTypes()) + " plugin(s) known");
    sendChangeMessage();
}

juce::StringArray AudioEngine::getAvailablePluginNames() const
{
    juce::StringArray names;

    for (const auto& type : knownPlugins.getTypes())
        if (type.isInstrument)
            names.addIfNotAlreadyThere (type.name);

    names.sortNatural();
    return names;
}

juce::String AudioEngine::getLoadedPluginName() const
{
    return plugin != nullptr ? plugin->getName() : juce::String();
}

juce::String AudioEngine::loadPlugin (const juce::String& name)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (name.isEmpty())
        return "no plugin name";

    if (plugin != nullptr && plugin->getName().equalsIgnoreCase (name))
        return {};

    if (! deviceOpen)
    {
        settings.pluginName = name;
        saveSettings();
        return {}; // listen-only or no device: loads when host mode starts
    }

    loadPluginCache();

    if (findPlugin (name) == nullptr)
        scanForPlugin (name);

    const auto description = findPlugin (name);

    if (description == nullptr)
        return "\"" + name + "\" not found in " + getVst3Format()->getDefaultLocationsToSearch().toString();

    auto* device = deviceManager.getCurrentAudioDevice();
    const auto sampleRate = device != nullptr ? device->getCurrentSampleRate() : 48000.0;
    const auto blockSize = device != nullptr ? device->getCurrentBufferSizeSamples() : 512;

    const auto startTime = juce::Time::getMillisecondCounterHiRes();
    juce::String error;
    auto instance = formatManager.createPluginInstance (*description, sampleRate, blockSize, error);

    if (instance == nullptr)
        return "could not load \"" + name + "\": " + error;

    // Restore the saved state (preset, sounds...) if it belongs to this plugin.
    if (settings.pluginState.getSize() > 0 && settings.pluginStateName.equalsIgnoreCase (description->name))
    {
        instance->setStateInformation (settings.pluginState.getData(), static_cast<int> (settings.pluginState.getSize()));
        log ("plugin state restored (" + juce::String (static_cast<int> (settings.pluginState.getSize())) + " bytes)");
    }

    // Swap with the callback removed, so the audio thread never sees a half-swapped plugin.
    unloadPlugin();
    plugin = std::move (instance);
    player.setPlugin (plugin.get());

    if (deviceOpen)
        deviceManager.addAudioCallback (&player);

    settings.pluginName = description->name;
    saveSettings();

    log ("plugin loaded: " + description->name + " " + description->version + " (" + description->manufacturerName + "), "
         + juce::String (plugin->getTotalNumOutputChannels()) + " output channels, "
         + juce::String (juce::Time::getMillisecondCounterHiRes() - startTime, 0) + " ms");

    sendChangeMessage();
    return {};
}

void AudioEngine::storePluginState()
{
    if (plugin == nullptr)
        return;

    juce::MemoryBlock state;
    plugin->getStateInformation (state);

    if (state.getSize() > 0)
    {
        settings.pluginStateName = plugin->getName();
        settings.pluginState = std::move (state);
    }
}

void AudioEngine::unloadPlugin()
{
    closePluginEditor();

    if (deviceOpen)
        deviceManager.removeAudioCallback (&player); // waits for the audio thread

    if (plugin != nullptr)
    {
        storePluginState();
        player.setPlugin (nullptr);
        plugin = nullptr;
        log ("plugin unloaded");
    }
}

//==============================================================================
void AudioEngine::showPluginEditor()
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (plugin == nullptr)
    {
        log ("no plugin loaded, no editor to show");
        return;
    }

    if (editorWindow == nullptr)
    {
        editorWindow = std::make_unique<PluginEditorWindow> (*plugin, [this]
        {
            // Called from the window's close button; delete it after that call returns.
            juce::MessageManager::callAsync ([safeThis = juce::WeakReference<AudioEngine> (this)]
            {
                if (auto* engine = safeThis.get())
                    engine->closePluginEditor();
            });
        });

        log ("plugin editor opened");
    }

    editorWindow->toFront (true);
    sendChangeMessage();
}

void AudioEngine::closePluginEditor()
{
    if (editorWindow == nullptr)
        return;

    editorWindow = nullptr;
    storePluginState();
    saveSettings();
    log ("plugin editor closed, plugin state saved");
    sendChangeMessage();
}

void AudioEngine::showSettingsDialog()
{
    if (settingsDialog != nullptr)
    {
        settingsDialog->setVisible (true);
        settingsDialog->toFront (true);
        return;
    }

    auto content = std::make_unique<AudioSettingsComponent> (*this);
    content->setSize (540, 640);

    juce::DialogWindow::LaunchOptions launch;
    launch.dialogTitle = "Glitter audio";
    launch.content.setOwned (content.release());
    launch.escapeKeyTriggersCloseButton = true;
    launch.useNativeTitleBar = true;
    launch.resizable = true;
    settingsDialog.reset (launch.create()); // closing it only hides it
    settingsDialog->setVisible (true);
}

void AudioEngine::saveSettings()
{
    storePluginState();

    if (! settings.save (AudioSettings::getDefaultFile()))
        log ("could not write " + AudioSettings::getDefaultFile().getFullPathName());
}

//==============================================================================
void AudioEngine::timerCallback()
{
    const auto peak = player.getAndResetPeak();
    const auto events = player.getAndResetMidiEventCount();
    const auto stale = player.getAndResetStaleCount();

    if (events > 0 || peak > 0.0f || stale > 0)
    {
        log ("last 1 s: " + juce::String (events) + " MIDI events to plugin, output peak "
             + juce::String (juce::Decibels::gainToDecibels (peak, -120.0f), 1) + " dBFS ("
             + juce::String (peak, 4) + ")"
             + (stale > 0 ? ", " + juce::String (stale) + " stale note-ons dropped" : juce::String())
             + (queue.getNumDropped() > 0 ? ", queue drops so far " + juce::String (static_cast<int> (queue.getNumDropped())) : juce::String()));
    }

    if (streamCopy != nullptr && streamCopy->isOpen())
    {
        auto& reader = streamCopy->getReader();
        const auto copyPeak = reader.getAndResetPeak();
        const auto underruns = reader.getAndResetUnderruns();
        const auto resyncs = reader.getAndResetResyncs();

        if (copyPeak > 0.0f || peak > 0.0f || underruns > 0 || resyncs > 0)
        {
            log ("stream copy last 1 s: " + juce::String (streamCopy->isFlowing() ? "flowing" : "NOT flowing")
                 + ", output peak " + juce::String (juce::Decibels::gainToDecibels (copyPeak, -120.0f), 1) + " dBFS ("
                 + juce::String (copyPeak, 4) + "), buffered " + juce::String (reader.getFillMs(), 1) + " ms"
                 + ", drift correction " + juce::String (reader.getCorrection() * 1.0e6, 0) + " ppm"
                 + (underruns > 0 ? ", " + juce::String (underruns) + " underruns" : juce::String())
                 + (resyncs > 0 ? ", " + juce::String (resyncs) + " resyncs" : juce::String())
                 + (streamCopy->getBuffer().getNumDroppedFrames() > 0
                        ? ", overflow drops so far " + juce::String (static_cast<juce::int64> (streamCopy->getBuffer().getNumDroppedFrames()))
                        : juce::String()));
        }
    }
}
} // namespace glitter::audio
