#include "AudioEngine.h"

#include "audio/AudioSettingsComponent.h"
#include "audio/PluginEditorWindow.h"

#if JUCE_WINDOWS
 #include "audio/Sq8lFormat.h"
#endif

#include <algorithm>
#include <functional>
#include <utility>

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

/** An absolute path for a folder from the settings or the command line ("~" allowed). */
juce::File toFolderFile (const juce::String& folder)
{
    if (folder.startsWithChar ('~') || juce::File::isAbsolutePath (folder))
        return juce::File (folder);

    return juce::File::getCurrentWorkingDirectory().getChildFile (folder);
}
} // namespace

//==============================================================================
/** Scans with the module lock held and remembers the files that gave no plugin. Returning
    false makes KnownPluginList blacklist the file, so it isn't retried on every scan. */
class AudioEngine::LockedScanner final : public juce::KnownPluginList::CustomScanner
{
public:
    explicit LockedScanner (juce::CriticalSection& l) : lock (l) {}

    bool findPluginTypesFor (juce::AudioPluginFormat& format,
                             juce::OwnedArray<juce::PluginDescription>& result,
                             const juce::String& fileOrIdentifier) override
    {
        {
            const juce::ScopedLock sl (lock);
            format.findAllTypesForFile (result, fileOrIdentifier);
        }

        if (! result.isEmpty())
            return true;

        const juce::ScopedLock sl (failedLock);
        failed.add (fileOrIdentifier);
        return false;
    }

    juce::StringArray takeFailedFiles()
    {
        const juce::ScopedLock sl (failedLock);
        auto result = failed;
        failed.clear();
        return result;
    }

private:
    juce::CriticalSection& lock;
    juce::CriticalSection failedLock;
    juce::StringArray failed;
};

//==============================================================================
/** Walks the plugin folders for .vst3 files and scans the new / changed ones, one at a time,
    through a PluginDirectoryScanner with a dead man's pedal file. */
class AudioEngine::ScanThread final : public juce::Thread
{
public:
    ScanThread (juce::KnownPluginList& listIn, juce::AudioPluginFormat& formatIn,
                juce::Array<juce::File> foldersIn, std::function<void()> onDone)
        : juce::Thread ("Glitter plugin scan"),
          list (listIn), format (formatIn), folders (std::move (foldersIn)), done (std::move (onDone))
    {
    }

    ~ScanThread() override
    {
        stopThread (15000);
    }

    juce::String getStatus() const
    {
        const juce::ScopedLock sl (statusLock);
        return status;
    }

    juce::StringArray getScannedFiles() const
    {
        const juce::ScopedLock sl (statusLock);
        return scannedFiles;
    }

    int getNumFilesFound() const noexcept     { return numFilesFound; }
    double getStartTime() const noexcept      { return startTime; }

    void run() override
    {
        startTime = juce::Time::getMillisecondCounterHiRes();
        setStatus ("Scanning: looking for VST3 files in " + juce::String (folders.size()) + " folder(s)...");

        // Find the .vst3 files folder by folder, so the log says what each one has. Anything
        // that isn't a .vst3 (VST2 .dll, presets, samples...) is ignored.
        juce::StringArray files;

        for (const auto& folder : folders)
        {
            if (threadShouldExit())
                break;

            if (! folder.isDirectory())
            {
                log ("scan: " + folder.getFullPathName() + " - not found, skipped");
                continue;
            }

            juce::FileSearchPath path;
            path.add (folder);
            const auto found = format.searchPathsForPlugins (path, true, false);

            for (const auto& f : found)
                files.addIfNotAlreadyThere (f, true);

            log ("scan: " + folder.getFullPathName() + " - " + juce::String (found.size()) + " .vst3 file(s)"
                 + (found.isEmpty() ? juce::String() : ": " + found.joinIntoString (", ")));
        }

        numFilesFound = files.size();
        findSq8l();

        juce::PluginDirectoryScanner scanner (list, format, {}, true, getScanCrashFile(), false);
        scanner.setFilesOrIdentifiersToScan (files); // also blacklists whatever crashed last time

        for (int index = 1; ! files.isEmpty() && ! threadShouldExit(); ++index)
        {
            const auto next = scanner.getNextPluginFileThatWillBeScanned();
            setStatus ("Scanning " + juce::String (juce::jmin (index, files.size())) + " / " + juce::String (files.size()) + ": " + next);

            juce::String scanned;
            const bool more = scanner.scanNextFile (true, scanned);

            if (scanned.isNotEmpty())
            {
                const juce::ScopedLock sl (statusLock);
                scannedFiles.add (scanned);
            }

            if (! more)
                break;
        }

        setStatus ("Scan finishing...");

        if (done != nullptr)
            done();
    }

private:
    juce::KnownPluginList& list;
    juce::AudioPluginFormat& format;
    const juce::Array<juce::File> folders;
    std::function<void()> done;

    juce::CriticalSection statusLock;
    juce::String status;
    juce::StringArray scannedFiles;
    std::atomic<int> numFilesFound { 0 };
    std::atomic<double> startTime { 0.0 };

    void setStatus (const juce::String& text)
    {
        const juce::ScopedLock sl (statusLock);
        status = text;
    }

    /** A-007: the one plugin that isn't a VST3. Looks for the file only; loads nothing. */
    void findSq8l()
    {
       #if JUCE_WINDOWS
        for (const auto& folder : folders)
        {
            if (threadShouldExit() || ! folder.isDirectory())
                continue;

            juce::FileSearchPath path;
            path.add (folder);

            for (const auto& file : Sq8lFormat().searchPathsForPlugins (path, true, false))
            {
                list.addType (Sq8lFormat::describe (juce::File (file)));
                log ("scan: SQ8L found (plays through the 32-bit helper): " + file);
            }
        }
       #endif
    }
};

AudioEngine::AudioEngine()
{
    formatManager.addFormat (std::make_unique<juce::VST3PluginFormat>()); // first: getVst3Format()

   #if JUCE_WINDOWS
    formatManager.addFormat (std::make_unique<Sq8lFormat>());
   #endif

    auto scanner = std::make_unique<LockedScanner> (moduleLock);
    lockedScanner = scanner.get();
    knownPlugins.setCustomScanner (std::move (scanner));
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

    loadPluginCache();
    logPluginFolders();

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

    // Host mode: look for new / changed plugins in the background (fast when nothing
    // changed). Listen-only: only when asked (--rescan-plugins or the Rescan button).
    if ((options.rescanPlugins || deviceOpen) && ! isScanning())
        rescanPlugins();

    options.rescanPlugins = false;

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

    if (scanThread != nullptr)
    {
        log ("stopping the plugin scan");
        scanThread = nullptr; // waits for the file being scanned
    }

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

    const auto error = loadPlugin (settings.pluginName);

    if (error.isNotEmpty())
        log ("plugin: " + error);

    applyStreamCopy();
}

void AudioEngine::stopHostMode()
{
    active.store (false, std::memory_order_relaxed);
    pluginSearch.reset(); // the saved choice is looked for again when host mode starts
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
    if (knownPlugins.getNumTypes() > 0 || isScanning())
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

//==============================================================================
juce::StringArray AudioEngine::getPluginFolders() const
{
    auto folders = settings.pluginFolders;

    for (const auto& folder : options.pluginFolders)
        AudioSettings::addFolderIfMissing (folders, toFolderFile (folder).getFullPathName());

    return folders;
}

bool AudioEngine::isRunOnlyPluginFolder (const juce::String& folder) const
{
    auto saved = settings.pluginFolders;
    return AudioSettings::addFolderIfMissing (saved, folder) // i.e. not a saved folder
        && getPluginFolders().contains (folder, true);
}

juce::Array<juce::File> AudioEngine::getPluginFolderFiles() const
{
    juce::Array<juce::File> files;

    for (const auto& folder : getPluginFolders())
        files.addIfNotAlreadyThere (toFolderFile (folder));

    return files;
}

bool AudioEngine::isInPluginFolders (const juce::String& fileOrIdentifier) const
{
    const juce::File file (fileOrIdentifier);

    for (const auto& folder : getPluginFolderFiles())
        if (file == folder || file.isAChildOf (folder))
            return true;

    return false;
}

void AudioEngine::logPluginFolders() const
{
    juce::StringArray lines;

    for (const auto& folder : getPluginFolders())
        lines.add (folder + (toFolderFile (folder).isDirectory() ? "" : " (not found)")
                   + (isRunOnlyPluginFolder (folder) ? " (--plugin-folder, this run only)" : ""));

    log ("plugin folders (VST3 only): " + (lines.isEmpty() ? juce::String ("none") : lines.joinIntoString ("; ")));
}

void AudioEngine::addPluginFolder (const juce::String& folder)
{
    JUCE_ASSERT_MESSAGE_THREAD

    const auto path = toFolderFile (folder).getFullPathName();

    if (! AudioSettings::addFolderIfMissing (settings.pluginFolders, path))
        return;

    log ("plugin folder added: " + path);
    logPluginFolders();
    saveSettings();
    sendChangeMessage();
    rescanPlugins();
}

void AudioEngine::removePluginFolder (const juce::String& folder)
{
    JUCE_ASSERT_MESSAGE_THREAD

    const auto removeFrom = [&folder] (juce::StringArray& list)
    {
        for (int i = list.size(); --i >= 0;)
            if (toFolderFile (list[i]) == toFolderFile (folder))
                list.remove (i);
    };

    removeFrom (settings.pluginFolders);
    removeFrom (options.pluginFolders);
    log ("plugin folder removed: " + folder);
    logPluginFolders();
    saveSettings();
    sendChangeMessage();
}

//==============================================================================
std::unique_ptr<juce::PluginDescription> AudioEngine::findPlugin (const juce::String& name) const
{
    const auto types = knownPlugins.getTypes();

    // The cache may still list a plugin whose file is gone (uninstalled since the last scan).
    const auto matches = [this, &name] (const juce::PluginDescription& type)
    {
        return type.name.equalsIgnoreCase (name) && isInPluginFolders (type.fileOrIdentifier)
            && juce::File (type.fileOrIdentifier).exists();
    };

    for (const auto& type : types)
        if (type.isInstrument && matches (type))
            return std::make_unique<juce::PluginDescription> (type);

    for (const auto& type : types)
        if (matches (type))
            return std::make_unique<juce::PluginDescription> (type);

    return nullptr;
}

void AudioEngine::scanForPlugin (const juce::String& name)
{
    auto* format = getVst3Format();

    if (format == nullptr || isScanning())
        return;

   #if JUCE_WINDOWS
    if (name.equalsIgnoreCase (Sq8lFormat::pluginName))
        for (const auto& folder : getPluginFolderFiles())
            if (const auto dll = folder.getChildFile (Sq8lFormat::fileName); Sq8lFormat::isSq8lFile (dll))
                knownPlugins.addType (Sq8lFormat::describe (dll));
   #endif

    // Quick path: a bundle named after the plugin, e.g. "Addictive Keys.vst3", directly in
    // one of the folders. Anything else is found by the background scan.
    for (const auto& folder : getPluginFolderFiles())
    {
        const auto candidate = folder.getChildFile (name + ".vst3");

        if (candidate.exists())
        {
            juce::OwnedArray<juce::PluginDescription> found;
            log ("scanning " + candidate.getFullPathName());
            knownPlugins.scanAndAddFile (candidate.getFullPathName(), true, found, *format);
        }
    }

    if (findPlugin (name) != nullptr)
        savePluginCache();
}

void AudioEngine::rescanPlugins()
{
    JUCE_ASSERT_MESSAGE_THREAD

    auto* format = getVst3Format();

    if (format == nullptr)
        return;

    if (isScanning())
    {
        rescanRequested = true; // folders changed mid-scan: go again afterwards
        return;
    }

    loadPluginCache();
    rescanRequested = false;

    if (pluginSearch.scanStarting())
        pluginLoadError.clear(); // "not found": this scan looks again

    const auto folders = getPluginFolderFiles();
    juce::StringArray names;

    for (const auto& f : folders)
        names.add (f.getFullPathName());

    const auto crashed = getScanCrashFile().existsAsFile() ? getScanCrashFile().loadFileAsString().trim() : juce::String();

    log ("scan started (background) in " + juce::String (folders.size()) + " folder(s): " + names.joinIntoString ("; ")
         + (crashed.isNotEmpty() ? "; crashed during the last scan, now blacklisted: " + crashed.replace ("\n", ", ") : juce::String()));

    scanThread = std::make_unique<ScanThread> (knownPlugins, *format, folders,
                                               [safeThis = juce::WeakReference<AudioEngine> (this)]
                                               {
                                                   juce::MessageManager::callAsync ([safeThis]
                                                   {
                                                       if (auto* engine = safeThis.get())
                                                           engine->scanFinished();
                                                   });
                                               });
    scanThread->startThread (juce::Thread::Priority::low);
    sendChangeMessage();
}

void AudioEngine::scanFinished()
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (scanThread == nullptr)
        return;

    scanThread->waitForThreadToExit (-1); // it has finished its work; only the exit is left
    const auto seconds = (juce::Time::getMillisecondCounterHiRes() - scanThread->getStartTime()) / 1000.0;
    const auto numFiles = scanThread->getNumFilesFound();
    const auto scanned = scanThread->getScannedFiles();
    scanThread = nullptr;

    const auto failed = lockedScanner->takeFailedFiles();

    for (const auto& f : failed)
        log ("scan: FAILED " + f + " - no plugin could be loaded from it; skipped from now on (blacklisted in "
             + getPluginCacheFile().getFileName() + ")");

    // Forget plugins whose files are gone.
    for (const auto& type : knownPlugins.getTypes())
        if (! juce::File (type.fileOrIdentifier).exists())
        {
            log ("scan: " + type.name + " is gone (" + type.fileOrIdentifier + "), removed from the cache");
            knownPlugins.removeType (type);
        }

    juce::StringArray skipped;

    for (const auto& f : knownPlugins.getBlacklistedFiles())
        if (isInPluginFolders (f) && ! failed.contains (f))
            skipped.add (juce::File (f).getFileName());

    savePluginCache();

    juce::StringArray instruments, effects;

    for (const auto& type : knownPlugins.getTypes())
        if (isInPluginFolders (type.fileOrIdentifier))
            (type.isInstrument ? instruments : effects).add (type.name + " (" + type.manufacturerName + ")");

    instruments.sortNatural();
    effects.sortNatural();

    log ("scan done in " + juce::String (seconds, 1) + " s: " + juce::String (numFiles) + " .vst3 file(s), "
         + juce::String (scanned.size()) + " scanned (new or changed" + (scanned.isEmpty() ? juce::String() : ": " + scanned.joinIntoString (", "))
         + "), " + juce::String (failed.size()) + " failed, "
         + juce::String (skipped.size()) + " skipped (failed or crashed before)");
    log ("scan: instruments (listed): " + (instruments.isEmpty() ? juce::String ("none") : instruments.joinIntoString (", ")));
    log ("scan: effects (not listed): " + (effects.isEmpty() ? juce::String ("none") : effects.joinIntoString (", ")));

    if (! skipped.isEmpty())
        log ("scan: skipped (failed or crashed before): " + skipped.joinIntoString (", "));

    juce::StringArray failedNames;

    for (const auto& f : failed)
        failedNames.add (juce::File (f).getFileName());

    lastScanResult = "Last scan: " + juce::String (instruments.size()) + " instrument(s), " + juce::String (effects.size())
                   + " effect(s) (not listed) in " + juce::String (numFiles) + " .vst3 file(s), " + juce::String (seconds, 1) + " s";

    if (! failedNames.isEmpty())
        lastScanResult << "\nFailed: " << failedNames.joinIntoString (", ");

    if (! skipped.isEmpty())
        lastScanResult << (failedNames.isEmpty() ? "\n" : "; ") << "Skipped (failed before): " << skipped.joinIntoString (", ");

    if (rescanRequested)
    {
        rescanPlugins();
        sendChangeMessage();
        return;
    }

    if (const auto name = pluginSearch.takeWaiting(); name.isNotEmpty() && deviceOpen)
    {
        const auto error = loadPlugin (name, PluginSearch::Attempt::afterScan);

        if (error.isNotEmpty())
            log ("plugin: " + error);
    }

    sendChangeMessage();
}

juce::String AudioEngine::getScanStatus() const
{
    if (scanThread != nullptr)
        return scanThread->getStatus()
             + (pluginSearch.getWaiting().isNotEmpty() ? "\n\"" + pluginSearch.getWaiting() + "\" loads when the scan is done" : juce::String());

    return lastScanResult;
}

std::vector<AudioEngine::InstrumentInfo> AudioEngine::getAvailableInstruments() const
{
    std::vector<InstrumentInfo> result;

    for (const auto& type : knownPlugins.getTypes())
    {
        if (! type.isInstrument || ! isInPluginFolders (type.fileOrIdentifier))
            continue;

        const auto duplicate = std::any_of (result.begin(), result.end(), [&type] (const InstrumentInfo& i)
        {
            return i.name.equalsIgnoreCase (type.name) && i.vendor.equalsIgnoreCase (type.manufacturerName);
        });

        if (! duplicate)
            result.push_back ({ type.name, type.manufacturerName, type.fileOrIdentifier });
    }

    std::sort (result.begin(), result.end(), [] (const InstrumentInfo& a, const InstrumentInfo& b)
    {
        const auto byName = a.name.compareNatural (b.name);
        return byName != 0 ? byName < 0 : a.vendor.compareNatural (b.vendor) < 0;
    });

    return result;
}

juce::StringArray AudioEngine::getAvailablePluginNames() const
{
    juce::StringArray names;

    for (const auto& i : getAvailableInstruments())
        names.addIfNotAlreadyThere (i.name);

    return names;
}

juce::String AudioEngine::getLoadedPluginName() const
{
    return plugin != nullptr ? plugin->getName() : juce::String();
}

juce::String AudioEngine::loadPlugin (const juce::String& name)
{
    return loadPlugin (name, PluginSearch::Attempt::chosen);
}

juce::String AudioEngine::loadPlugin (const juce::String& name, PluginSearch::Attempt attempt)
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (name.isEmpty())
        return "no plugin name";

    if (plugin != nullptr && plugin->getName().equalsIgnoreCase (name) && ! needsPluginReload())
    {
        pluginSearch.reset();
        pluginLoadError.clear();
        return {};
    }

    if (! deviceOpen)
    {
        settings.pluginName = name;
        saveSettings();
        sendChangeMessage();
        return {}; // listen-only or no device: loads when host mode starts
    }

    loadPluginCache();

    if (isScanning())
    {
        // Loading a plugin while the scan opens modules isn't safe in JUCE: wait for it.
        pluginSearch.waitForScan (name);
        settings.pluginName = name;
        saveSettings();
        log ("plugin: \"" + name + "\" loads when the plugin scan has finished");
        sendChangeMessage();
        return "\"" + name + "\" loads when the plugin scan has finished";
    }

    if (findPlugin (name) == nullptr)
        scanForPlugin (name);

    const auto description = findPlugin (name);

    if (description == nullptr)
    {
        if (pluginSearch.shouldScanFor (name, attempt))
        {
            pluginLoadError.clear();
            rescanPlugins();
            return "\"" + name + "\" is not in the plugin cache yet; scanning the plugin folders";
        }

        // Don't scan again by itself: nothing has changed since the scan that just finished.
        pluginLoadError = "\"" + name + "\" was not found in the plugin folders. Add its folder below, or install it and press Rescan.";
        sendChangeMessage();
        return pluginLoadError;
    }

    pluginSearch.reset();
    pluginLoadError = createAndSwapPlugin (*description);
    sendChangeMessage();
    return pluginLoadError;
}

juce::String AudioEngine::reloadPlugin()
{
    const auto error = loadPlugin (settings.pluginName);

    if (error.isNotEmpty())
        log ("plugin: " + error);

    return error;
}

juce::String AudioEngine::getPluginProblem() const
{
    return helperPlugin != nullptr && helperPlugin->getProblem().isNotEmpty() ? helperPlugin->getProblem() : pluginLoadError;
}

bool AudioEngine::needsPluginReload() const
{
    return plugin == nullptr ? pluginLoadError.isNotEmpty()
                             : helperPlugin != nullptr && helperPlugin->getProblem().isNotEmpty();
}

juce::String AudioEngine::createAndSwapPlugin (const juce::PluginDescription& description)
{
    // A crashed or hung helper goes first, so that two SQ8Ls never share its data folder.
    if (plugin != nullptr && needsPluginReload())
        unloadPlugin();

    auto* device = deviceManager.getCurrentAudioDevice();
    const auto sampleRate = device != nullptr ? device->getCurrentSampleRate() : 48000.0;
    const auto blockSize = device != nullptr ? device->getCurrentBufferSizeSamples() : 512;

    const auto startTime = juce::Time::getMillisecondCounterHiRes();
    juce::String error;
    std::unique_ptr<juce::AudioPluginInstance> instance;

    {
        const juce::ScopedLock sl (moduleLock);
        instance = formatManager.createPluginInstance (description, sampleRate, blockSize, error);
    }

    if (instance == nullptr)
    {
        if (deviceOpen)
            deviceManager.addAudioCallback (&player); // back, if the old plugin was unloaded above

        return "could not load \"" + description.name + "\": " + error;
    }

    // Restore the saved state (preset, sounds...) if it belongs to this plugin.
    if (const auto* state = settings.findPluginState (description.name))
    {
        instance->setStateInformation (state->getData(), static_cast<int> (state->getSize()));
        log ("plugin state restored (" + juce::String (static_cast<int> (state->getSize())) + " bytes)");
    }

    // Swap with the callback removed, so the audio thread never sees a half-swapped plugin.
    unloadPlugin();
    plugin = std::move (instance);
    player.setPlugin (plugin.get());
    helperPlugin = dynamic_cast<HelperHostedPlugin*> (plugin.get());

    loggedHelperProblem.clear();

    if (helperPlugin != nullptr)
        helperPlugin->onChange = [this] { helperPluginChanged(); };

    if (deviceOpen)
        deviceManager.addAudioCallback (&player);

    settings.pluginName = description.name;
    saveSettings();

    log ("plugin loaded: " + description.name + " " + description.version + " (" + description.manufacturerName + "), "
         + juce::String (plugin->getTotalNumOutputChannels()) + " output channels, "
         + juce::String (juce::Time::getMillisecondCounterHiRes() - startTime, 0) + " ms"
         + (helperPlugin != nullptr ? ", in its helper process, added latency " + juce::String (plugin->getLatencySamples()) + " samples ("
                                          + juce::String (1000.0 * plugin->getLatencySamples() / sampleRate, 2) + " ms)"
                                    : juce::String()));
    return {};
}

void AudioEngine::helperPluginChanged()
{
    const auto problem = helperPlugin->getProblem();

    if (problem != std::exchange (loggedHelperProblem, problem))
        log ("plugin: " + (problem.isNotEmpty() ? problem : juce::String ("the helper process answers again")));

    if (helperWindowOpen && ! helperPlugin->isOwnWindowOpen())
        pluginWindowClosed(); // by the user, or with the helper

    sendChangeMessage();
}

void AudioEngine::storePluginState()
{
    if (plugin == nullptr)
        return;

    juce::MemoryBlock state;
    plugin->getStateInformation (state);

    if (state.getSize() > 0)
        settings.storePluginState (plugin->getName(), std::move (state));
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
        helperPlugin = nullptr;

        const juce::ScopedLock sl (moduleLock); // see moduleLock
        plugin = nullptr;
        log ("plugin unloaded");
    }
}

//==============================================================================
void AudioEngine::showPluginEditor()
{
    JUCE_ASSERT_MESSAGE_THREAD

    if (deviceOpen && needsPluginReload())
        reloadPlugin();

    if (plugin == nullptr)
    {
        log ("no plugin loaded, no editor to show");
        return;
    }

    if (helperPlugin != nullptr)
    {
        const bool wasOpen = std::exchange (helperWindowOpen, helperPlugin->showOwnWindow());

        if (! helperWindowOpen)
            log ("the plugin's helper could not show its window");
        else if (! wasOpen)
            log ("plugin editor opened (by the helper process)");

        sendChangeMessage();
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
    if (! isPluginEditorOpen())
        return;

    editorWindow = nullptr;

    if (helperPlugin != nullptr)
        helperPlugin->closeOwnWindow();

    pluginWindowClosed();
}

void AudioEngine::pluginWindowClosed()
{
    helperWindowOpen = false;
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
    content->setSize (540, 830);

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

    if (helperPlugin != nullptr)
        if (const auto statistics = helperPlugin->takeStatistics(); statistics.isNotEmpty())
            log ("helper last 1 s: " + statistics);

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
