#include "AudioSettingsComponent.h"

#include "audio/AudioEngine.h"

namespace glitter::audio
{
AudioSettingsComponent::AudioSettingsComponent (AudioEngine& engineIn)
    : engine (engineIn)
{
    addAndMakeVisible (listenOnlyButton);
    addAndMakeVisible (pluginLabel);
    addAndMakeVisible (pluginBox);
    addAndMakeVisible (rescanButton);
    addAndMakeVisible (editorButton);
    addAndMakeVisible (statusLabel);

    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setMinimumHorizontalScale (1.0f);

    listenOnlyButton.onClick = [this]
    {
        engine.setListenOnly (listenOnlyButton.getToggleState());
    };

    pluginBox.onChange = [this]
    {
        const auto name = instrumentNames[pluginBox.getSelectedId() - 1];

        if (name.isNotEmpty() && (name != engine.getLoadedPluginName() || engine.needsPluginReload()))
        {
            const auto error = engine.loadPlugin (name);

            if (error.isNotEmpty())
                statusLabel.setText (error, juce::dontSendNotification);
        }
    };

    rescanButton.onClick = [this] { engine.rescanPlugins(); };
    editorButton.onClick = [this]
    {
        if (engine.needsPluginReload())
            engine.reloadPlugin();
        else
            engine.showPluginEditor();
    };

    // Plugin folders (A-006)
    for (auto* c : std::initializer_list<juce::Component*> { &foldersHeading, &folderList, &addFolderButton,
                                                             &removeFolderButton, &scanStatusLabel })
        addAndMakeVisible (c);

    foldersHeading.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    folderList.setModel (this);
    folderList.setRowHeight (22);
    folderList.setOutlineThickness (1);
    folderList.setColour (juce::ListBox::outlineColourId, juce::Colours::grey.withAlpha (0.5f));
    scanStatusLabel.setJustificationType (juce::Justification::topLeft);
    scanStatusLabel.setMinimumHorizontalScale (1.0f);
    addFolderButton.onClick = [this] { chooseFolderToAdd(); };
    removeFolderButton.onClick = [this]
    {
        const auto row = folderList.getSelectedRow();

        if (juce::isPositiveAndBelow (row, folders.size()))
            engine.removePluginFolder (folders[row]);
    };

    // Stream copy (A-005)
    for (auto* c : std::initializer_list<juce::Component*> { &streamHeading, &streamCopyButton, &streamDeviceLabel, &streamDeviceBox,
                                                             &streamGainLabel, &streamGainSlider, &streamStatusLabel })
        addAndMakeVisible (c);

    streamHeading.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    streamStatusLabel.setJustificationType (juce::Justification::topLeft);
    streamStatusLabel.setMinimumHorizontalScale (1.0f);
    streamCopyButton.onClick = [this] { applyStreamCopyChoice(); };
    streamDeviceBox.onChange = [this] { applyStreamCopyChoice(); };
    streamGainSlider.setRange (0.0, 100.0, 1.0);
    streamGainSlider.setTextValueSuffix (" %");
    streamGainSlider.setValue (engine.getSettings().streamCopyGain * 100.0, juce::dontSendNotification);
    streamGainSlider.onValueChange = [this] { engine.setStreamCopyGain (static_cast<float> (streamGainSlider.getValue() / 100.0)); };

    setSize (540, 830);

    engine.addChangeListener (this);
    refresh();
    startTimer (500); // stream-copy and scan status lines
}

AudioSettingsComponent::~AudioSettingsComponent()
{
    stopTimer();
    folderList.setModel (nullptr);
    engine.removeChangeListener (this);
}

void AudioSettingsComponent::timerCallback()
{
    streamStatusLabel.setText ("Status: " + engine.getStreamCopyStatus(), juce::dontSendNotification);

    const auto scanStatus = engine.getScanStatus();
    scanStatusLabel.setText (scanStatus.isNotEmpty() ? scanStatus : juce::String ("Not scanned yet in this run (Rescan to look for new plugins)"),
                             juce::dontSendNotification);

    if (wasScanning != engine.isScanning())
        refreshPlugins();
}

//==============================================================================
int AudioSettingsComponent::getNumRows()
{
    return folders.size();
}

void AudioSettingsComponent::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (! juce::isPositiveAndBelow (row, folders.size()))
        return;

    const auto& laf = getLookAndFeel();

    if (selected)
        g.fillAll (laf.findColour (juce::TextEditor::highlightColourId));

    const auto& folder = folders[row];
    const juce::File file (folder);
    juce::String note;

    if (! (folder.startsWithChar ('~') || juce::File::isAbsolutePath (folder)) || ! file.isDirectory())
        note = "  (not found)";

    if (engine.isRunOnlyPluginFolder (folder))
        note += "  (--plugin-folder, this run only)";

    g.setColour (laf.findColour (juce::ListBox::textColourId));
    g.setFont (juce::FontOptions (14.0f));
    g.drawText (folder + note, 6, 0, width - 12, height, juce::Justification::centredLeft, true);
}

void AudioSettingsComponent::selectedRowsChanged (int)
{
    removeFolderButton.setEnabled (juce::isPositiveAndBelow (folderList.getSelectedRow(), folders.size()));
}

void AudioSettingsComponent::chooseFolderToAdd()
{
    const auto start = juce::File::isAbsolutePath (folders[folderList.getSelectedRow()])
                         ? juce::File (folders[folderList.getSelectedRow()])
                         : juce::File::getSpecialLocation (juce::File::userHomeDirectory);

    folderChooser = std::make_unique<juce::FileChooser> ("Add a folder with VST3 plugins", start);
    folderChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                [safeThis = juce::Component::SafePointer<AudioSettingsComponent> (this)] (const juce::FileChooser& chooser)
                                {
                                    const auto folder = chooser.getResult();

                                    if (safeThis != nullptr && folder != juce::File() && folder.isDirectory())
                                        safeThis->engine.addPluginFolder (folder.getFullPathName());
                                });
}

void AudioSettingsComponent::refreshFolders()
{
    const auto newFolders = engine.getPluginFolders();

    if (newFolders != folders)
    {
        folders = newFolders;
        folderList.updateContent();
        folderList.deselectAllRows();
    }

    folderList.repaint();
    selectedRowsChanged (folderList.getSelectedRow());
}

void AudioSettingsComponent::refreshPlugins()
{
    wasScanning = engine.isScanning();

    const auto instruments = engine.getAvailableInstruments();
    const auto current = engine.getLoadedPluginName().isNotEmpty() ? engine.getLoadedPluginName()
                                                                   : engine.getSettings().pluginName;

    pluginBox.clear (juce::dontSendNotification);
    instrumentNames.clear();
    int selectedId = 0;
    juce::String textWhenNothingSelected ("(none)");

    for (const auto& i : instruments)
    {
        instrumentNames.add (i.name);
        const auto id = instrumentNames.size();
        pluginBox.addItem (i.vendor.isNotEmpty() ? i.name + "  -  " + i.vendor : i.name, id);

        if (selectedId == 0 && i.name.equalsIgnoreCase (current))
            selectedId = id;
    }

    if (selectedId == 0 && current.isNotEmpty())
    {
        instrumentNames.add (current);
        const auto text = current + (engine.isScanning() ? "  (scanning...)" : "  (not found in the plugin folders)");
        pluginBox.addItem (text, instrumentNames.size());

        // Missing: shown but not selected, so that choosing it again counts as a change and retries.
        if (engine.isScanning())
            selectedId = instrumentNames.size();
        else
            textWhenNothingSelected = text;
    }

    pluginBox.setTextWhenNothingSelected (textWhenNothingSelected);

    pluginBox.setSelectedId (selectedId, juce::dontSendNotification);

    rescanButton.setButtonText (engine.isScanning() ? "Scanning..." : "Rescan");
    rescanButton.setEnabled (! engine.isScanning());
    timerCallback();
}

void AudioSettingsComponent::applyStreamCopyChoice()
{
    const auto index = streamDeviceBox.getSelectedId() - 2; // id 1 = system default
    const auto device = index >= 0 ? streamDeviceNames[index] : juce::String();
    engine.setStreamCopy (streamCopyButton.getToggleState(), device);
}

void AudioSettingsComponent::refreshStreamCopy()
{
    streamCopyButton.setToggleState (engine.isStreamCopyOn(), juce::dontSendNotification);

    streamDeviceNames = engine.getStreamCopyDeviceNames();
    const auto choice = engine.getStreamCopyDeviceChoice();

    if (choice.isNotEmpty() && ! streamDeviceNames.contains (choice, true))
    {
        bool partial = false;

        for (const auto& n : streamDeviceNames)
            partial = partial || n.containsIgnoreCase (choice);

        if (! partial)
            streamDeviceNames.add (choice); // saved choice not present right now: keep showing it
    }

    streamDeviceBox.clear (juce::dontSendNotification);
    streamDeviceBox.addItem ("System default output", 1);

    for (int i = 0; i < streamDeviceNames.size(); ++i)
        streamDeviceBox.addItem (streamDeviceNames[i], i + 2);

    int selected = 1;

    if (choice.isNotEmpty())
    {
        for (int i = streamDeviceNames.size(); --i >= 0;)
            if (streamDeviceNames[i].containsIgnoreCase (choice))
                selected = i + 2;

        for (int i = 0; i < streamDeviceNames.size(); ++i)
            if (streamDeviceNames[i].equalsIgnoreCase (choice))
                selected = i + 2;
    }

    streamDeviceBox.setSelectedId (selected, juce::dontSendNotification);

    const bool hostMode = ! engine.isListenOnly();
    streamCopyButton.setEnabled (hostMode);
    streamDeviceBox.setEnabled (hostMode);
    streamGainSlider.setEnabled (hostMode);
    timerCallback();
}

void AudioSettingsComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void AudioSettingsComponent::updateDeviceSelector()
{
    // The device selector touches the device manager; in listen-only mode it stays away so
    // no device gets opened behind the user's back.
    const bool wantSelector = engine.isDeviceOpen();

    if (wantSelector && deviceSelector == nullptr)
    {
        deviceSelector = std::make_unique<juce::AudioDeviceSelectorComponent> (
            engine.getDeviceManager(),
            0, 0,     // no inputs
            2, 2,     // stereo out
            false, false, true, false);
        addAndMakeVisible (*deviceSelector);
        resized();
    }
    else if (! wantSelector && deviceSelector != nullptr)
    {
        deviceSelector = nullptr;
        resized();
    }
}

void AudioSettingsComponent::refresh()
{
    listenOnlyButton.setToggleState (engine.isListenOnly(), juce::dontSendNotification);

    // The choice can be made in listen-only mode too: it is saved and loads in host mode.
    refreshPlugins();
    refreshFolders();

    const auto problem = engine.isDeviceOpen() ? engine.getPluginProblem() : juce::String();
    const bool reload = engine.isDeviceOpen() && engine.needsPluginReload();
    editorButton.setButtonText (reload ? "Load it again" : "Open plugin window");
    editorButton.setEnabled (engine.getLoadedPluginName().isNotEmpty() || reload);
    statusLabel.setColour (juce::Label::textColourId, problem.isNotEmpty() ? juce::Colours::orange
                                                                           : getLookAndFeel().findColour (juce::Label::textColourId));

    statusLabel.setText (problem.isNotEmpty() ? problem : engine.getDeviceDescription()
                             + (engine.getLoadedPluginName().isNotEmpty() ? "\nPlugin: " + engine.getLoadedPluginName()
                                                                          : juce::String()),
                         juce::dontSendNotification);

    refreshStreamCopy();
    updateDeviceSelector();
}

void AudioSettingsComponent::paint (juce::Graphics& g)
{
    g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
}

void AudioSettingsComponent::resized()
{
    auto area = getLocalBounds().reduced (12);

    listenOnlyButton.setBounds (area.removeFromTop (26));
    area.removeFromTop (8);

    auto row = area.removeFromTop (26);
    pluginLabel.setBounds (row.removeFromLeft (80));
    editorButton.setBounds (row.removeFromRight (140));
    row.removeFromRight (6);
    rescanButton.setBounds (row.removeFromRight (70));
    row.removeFromRight (6);
    pluginBox.setBounds (row);

    area.removeFromTop (6);
    statusLabel.setBounds (area.removeFromTop (44));
    area.removeFromTop (6);

    foldersHeading.setBounds (area.removeFromTop (22));
    row = area.removeFromTop (5 * 22 + 2);
    auto buttons = row.removeFromRight (90);
    row.removeFromRight (6);
    folderList.setBounds (row);
    addFolderButton.setBounds (buttons.removeFromTop (26));
    buttons.removeFromTop (6);
    removeFolderButton.setBounds (buttons.removeFromTop (26));
    area.removeFromTop (4);
    scanStatusLabel.setBounds (area.removeFromTop (60));
    area.removeFromTop (8);

    streamHeading.setBounds (area.removeFromTop (22));
    streamCopyButton.setBounds (area.removeFromTop (26));
    area.removeFromTop (4);

    row = area.removeFromTop (26);
    streamDeviceLabel.setBounds (row.removeFromLeft (80));
    streamDeviceBox.setBounds (row);
    area.removeFromTop (4);

    row = area.removeFromTop (26);
    streamGainLabel.setBounds (row.removeFromLeft (80));
    streamGainSlider.setBounds (row);
    area.removeFromTop (4);

    streamStatusLabel.setBounds (area.removeFromTop (40));
    area.removeFromTop (8);

    if (deviceSelector != nullptr)
        deviceSelector->setBounds (area);
}
} // namespace glitter::audio
