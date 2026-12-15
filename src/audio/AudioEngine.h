#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "audio/AudioOptions.h"
#include "audio/AudioSettings.h"
#include "audio/PluginPlayer.h"
#include "audio/StreamCopyOutput.h"
#include "core/NoteEventQueue.h"
#include "core/NoteSink.h"

#include <atomic>
#include <memory>

namespace glitter::audio
{
class PluginEditorWindow;

/** Host mode: opens the audio device (ASIO "Focusrite USB ASIO" if present, else the
    platform default), hosts one VST3 instrument and plays the notes it is pushed.

    It is a NoteSink: MainComponent adds it to its NoteFanout *before* the note source starts.
    push() goes into the engine's own NoteEventQueue, which the audio thread (PluginPlayer)
    drains each block. In listen-only mode no device is opened and push() discards events.

    Everything except push() is message-thread only. Settings live in
    <user app data>/Glitter/audio.xml (AudioSettings); the scanned-plugin cache in
    <user app data>/Glitter/plugins.xml.

    Sends a change message (juce::ChangeBroadcaster) whenever its state changes (device
    opened/closed, plugin loaded, listen-only toggled), for settings UIs.
*/
class AudioEngine final : public NoteSink,
                          public juce::ChangeBroadcaster,
                          private juce::ChangeListener,
                          private juce::AsyncUpdater,
                          private juce::Timer
{
public:
    AudioEngine();
    ~AudioEngine() override;

    /** NoteSink: any (one) producer thread. Real-time safe. */
    bool push (const NoteEvent& event) noexcept override;

    /** Loads the saved settings, applies the command-line options and, shortly after (once
        the window is up), opens the device and loads the plugin. Message thread. */
    void start (const AudioOptions& options);

    /** Saves settings and plugin state, closes the editor, device and plugin. Idempotent;
        the destructor calls it. */
    void shutdown();

    // --- Listen-only (A-004) -----------------------------------------------------------
    /** True if listen-only is on (saved setting or --listen-only for this run). */
    bool isListenOnly() const noexcept          { return settings.listenOnly || options.listenOnly; }

    /** True while the audio device is open (host mode running). */
    bool isDeviceOpen() const noexcept          { return deviceOpen; }

    /** Turns host mode off (closes device + plugin) or back on. Saved as the setting. */
    void setListenOnly (bool shouldBeListenOnly);

    // --- Device (A-001) ----------------------------------------------------------------
    juce::AudioDeviceManager& getDeviceManager() noexcept    { return deviceManager; }

    /** Current settings (device state and buffer size reflect the live device). */
    const AudioSettings& getSettings() const noexcept       { return settings; }

    /** Changes the device buffer size (if the device supports it) and saves. */
    void setBufferSize (int samples);

    /** One-line description of the open device, or why there is none. */
    juce::String getDeviceDescription() const;

    // --- Stream copy (A-005) -----------------------------------------------------------
    /** A copy of the plugin output on a second, normal output (WASAPI shared on Windows), so
        Discord / OBS can capture it; the main (ASIO) output is unchanged. Off by default;
        when off no second device is opened. */
    bool isStreamCopyOn() const;

    /** The chosen copy output: empty = system default, else a device name (or part of one). */
    juce::String getStreamCopyDeviceChoice() const;

    /** Turns the copy on/off and picks its output (empty = system default). Saved. */
    void setStreamCopy (bool shouldBeOn, const juce::String& deviceName);

    /** Linear gain 0..1 for the copy only. Saved. */
    void setStreamCopyGain (float gain);

    /** Outputs the copy can use (rescans; message thread). */
    juce::StringArray getStreamCopyDeviceNames();

    /** One line: the copy's device and whether audio flows, or why it is off. */
    juce::String getStreamCopyStatus();

    // --- Plugin (A-002 / A-003) --------------------------------------------------------
    /** Names of the instrument plugins in the scanned-plugin cache, sorted. */
    juce::StringArray getAvailablePluginNames() const;

    /** Name of the loaded plugin, or empty. */
    juce::String getLoadedPluginName() const;

    /** Loads an instrument by name (scanning for it if it isn't in the cache), replacing the
        current one, and saves it as the choice. Returns an error message, empty on success.
        In listen-only mode only the choice is saved. */
    juce::String loadPlugin (const juce::String& name);

    /** Rescans every VST3 folder (blocks the message thread while scanning). */
    void rescanPlugins();

    /** Opens (or brings to front) the plugin's own editor window. */
    void showPluginEditor();
    void closePluginEditor();
    bool isPluginEditorOpen() const noexcept    { return editorWindow != nullptr; }

    /** Opens AudioSettingsComponent in a non-modal window (testing aid until C-002's
        settings window). */
    void showSettingsDialog();

    /** Writes audio.xml now (plugin state included). */
    void saveSettings();

private:
    NoteEventQueue queue;
    PluginPlayer player { queue };
    std::unique_ptr<StreamCopyOutput> streamCopy;   // created on first use, kept until the engine dies
    juce::String streamCopyError;
    std::atomic<bool> active { false };

    AudioSettings settings;
    AudioOptions options;
    bool started = false;
    bool deviceOpen = false;
    juce::String deviceError;

    juce::AudioDeviceManager deviceManager;
    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    std::unique_ptr<PluginEditorWindow> editorWindow;
    std::unique_ptr<juce::DialogWindow> settingsDialog;   // non-modal; hidden on close

    void handleAsyncUpdate() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void startHostMode();
    void stopHostMode();
    bool openDevice();
    void closeDevice();
    void unloadPlugin();
    void storePluginState();
    void storeDeviceState();
    void applyStreamCopy();
    void closeStreamCopy();
    StreamCopyOutput& getStreamCopyOutput();

    std::unique_ptr<juce::PluginDescription> findPlugin (const juce::String& name) const;
    void scanForPlugin (const juce::String& name);
    void loadPluginCache();
    void savePluginCache() const;
    juce::AudioPluginFormat* getVst3Format() const;

    JUCE_DECLARE_WEAK_REFERENCEABLE (AudioEngine)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
} // namespace glitter::audio
