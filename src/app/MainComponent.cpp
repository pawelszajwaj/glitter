#include "MainComponent.h"

#include "app/SettingsComponent.h"
#include "app/SettingsWindow.h"
#include "app/SetupPickerComponent.h" // V-001
#include "app/SetupShortcuts.h"        // V-020
#include "app/EditorScript.h"          // V-006
#include "app/SetupEditorComponent.h"  // V-006
#include "app/SetupEditorWindow.h"     // V-006
#include "audio/AudioSettingsComponent.h"
#include "core/DemoNoteSource.h"
#include "midi/MidiInputSource.h"

namespace glitter
{
MainComponent::MainComponent (const AppOptions& options)
    : demoMode (options.demo)
{
    setOpaque (true);
    setSize (1280, 720);
    setWantsKeyboardFocus (true);

    renderer.attachTo (*this);

    noteFanout.add (noteQueue);
    noteFanout.add (audioEngine); // Lane A: before any note source starts
    audioEngine.start (audio::AudioOptions::fromCommandLine (juce::JUCEApplication::getCommandLineParameterArray())); // Lane A

    if (demoMode)
    {
        noteSource = std::make_unique<DemoNoteSource>();
    }
    else
    {
        auto input = std::make_unique<midi::MidiInputSource>();
        input->setPreferredDevice (settings.getMidiInputIdentifier(), settings.getMidiInputName());
        midiThru.configure (settings.getMidiThruEnabled(), { settings.getMidiThruName(), settings.getMidiThruIdentifier() });
        input->setThru (&midiThru);
        midiInput = input.get();
        noteSource = std::move (input);
    }

    noteSource->start (noteFanout);

    // Pedal display: --pedal wins (for this run only), else the saved choice.
    setPedalDisplay (render::RenderSettings::pedalDisplayFromString (options.pedalDisplay.isNotEmpty()
                                                                         ? options.pedalDisplay
                                                                         : settings.getPedalDisplay()),
                     false);

    // V-001: visual setup: --setup wins (for this run only), else the saved choice.
    setupLibrary.reload();
    {
        const auto wanted = options.setupName.isNotEmpty() ? options.setupName : settings.getSetupName();

        if (! selectSetup (wanted, false))
        {
            if (wanted.isNotEmpty())
                juce::Logger::writeToLog ("Setups: no setup named '" + wanted + "', using the default");

            selectSetup (setupLibrary.getSetups().front().name, false);
        }

        setupToastUntil = 0.0;   // no name pop-up at launch
    }

    keyRange = settings.getKeyRange();
    setKeyRange (keyRange);
    showFps = settings.getShowFps();
    fullscreenRestorePending = settings.getFullscreen();
    settingsPending = options.openSettings;
    setupEditorPending = options.editSetup;   // V-006

    if (options.editorScript.isNotEmpty())    // V-006
        editorScript = std::make_unique<EditorScript> (*this, juce::File::getCurrentWorkingDirectory().getChildFile (options.editorScript));

    gearOverlay.onClick = [this] { openSettings(); };

    // Show the gear for a few seconds after launch, so it can be found.
    lastMouseMoveTime = juce::Time::getMillisecondCounterHiRes() * 0.001 + gearHideDelaySeconds;

    startTimerHz (overlayTimerHz);
}

MainComponent::~MainComponent()
{
    stopTimer();
    editorScript = nullptr;       // V-006
    setupEditorWindow = nullptr;  // V-006
    settingsWindow = nullptr;
    applyFullscreen (false); // leave kiosk mode without changing the saved setting

    if (keyWindow != nullptr)
        keyWindow->removeKeyListener (this);

    fpsOverlay.unembed();
    gearOverlay.unembed();
    setupOverlay.unembed(); // V-001

    if (noteSource != nullptr)
        noteSource->stop();

    audioEngine.shutdown(); // Lane A

    renderer.detach();
    settings.save();
}

//==============================================================================
void MainComponent::openSettings()
{
    if (settingsWindow == nullptr)
    {
        auto content = std::make_unique<SettingsComponent> (*this, createAudioSettings(), createVisualsSettings());
        settingsWindow = std::make_unique<SettingsWindow> (std::move (content));
        settingsWindow->onCloseRequested = [safeThis = SafePointer<MainComponent> (this)]
        {
            // Called from inside the window: delete it after the callback has returned.
            juce::MessageManager::callAsync ([safeThis] { if (safeThis != nullptr) safeThis->closeSettings(); });
        };

        if (auto* top = getTopLevelComponent())
            settingsWindow->centreAroundComponent (top, settingsWindow->getWidth(), settingsWindow->getHeight());
    }

    settingsWindow->setAlwaysOnTop (isFullscreen()); // stay above the fullscreen view
    settingsWindow->setVisible (true);
    settingsWindow->toFront (true);
}

void MainComponent::closeSettings()
{
    settingsWindow = nullptr;
    settings.save();
}

std::unique_ptr<juce::Component> MainComponent::createAudioSettings()
{
    return std::make_unique<audio::AudioSettingsComponent> (audioEngine);
}

std::unique_ptr<juce::Component> MainComponent::createVisualsSettings()
{
    return std::make_unique<SetupPickerComponent> (*this); // V-001: setup picker (full editor: V-006)
}

//============================================================================== V-001
bool MainComponent::selectSetup (const juce::String& name, bool remember)
{
    const auto* setup = setupLibrary.find (name);

    if (setup == nullptr)
        return false;

    renderer.setSetup (*setup);
    setupLibrary.rememberShown (setup->name);   // V-020
    juce::Logger::writeToLog ("Setups: showing " + getSetupToastText());

    if (remember)
        settings.setSetupName (setup->name);

    setupToastUntil = juce::Time::getMillisecondCounterHiRes() * 0.001 + 2.0;
    updateOverlays();
    return true;
}

void MainComponent::setPedalDisplay (render::RenderSettings::PedalDisplay pedal, bool remember)
{
    auto s = renderer.getSettings();
    s.pedal = pedal;
    renderer.setSettings (s);

    if (remember)
        settings.setPedalDisplay (render::RenderSettings::toString (pedal));
}

void MainComponent::cycleSetup (int steps)
{
    if (const auto* next = setupLibrary.getRelativeInGroup (renderer.getSetupName(), steps))
        selectSetup (next->name, true);
}

void MainComponent::cycleSetupGroup()   // V-020
{
    if (const auto* next = setupLibrary.getFromNextGroup (renderer.getSetupName()))
        selectSetup (next->name, true);
}

juce::String MainComponent::getSetupToastText() const   // V-020
{
    const auto name = renderer.getSetupName();
    const auto position = setupLibrary.getGroupPosition (name);

    if (! position.has_value())
        return "Setup: " + name;

    return render::SetupLibrary::getGroupName (position->group) + ": " + name + " ("
           + juce::String (position->index + 1) + " of " + juce::String (position->count) + ")";
}

void MainComponent::reloadSetups()
{
    const auto current = renderer.getSetupName();
    setupLibrary.reload();

    if (! selectSetup (current, false))
        selectSetup (setupLibrary.getSetups().front().name, false);
}

//============================================================================== V-006
void MainComponent::openSetupEditor()
{
    if (setupEditorWindow == nullptr)
    {
        setupEditorWindow = std::make_unique<SetupEditorWindow> (std::make_unique<SetupEditorComponent> (*this));
        setupEditorWindow->onCloseRequested = [safeThis = SafePointer<MainComponent> (this)]
        {
            juce::MessageManager::callAsync ([safeThis] { if (safeThis != nullptr) safeThis->closeSetupEditor(); });
        };
    }

    setupEditorWindow->setAlwaysOnTop (isFullscreen());
    setupEditorWindow->setVisible (true);
    setupEditorWindow->toFront (true);
}

void MainComponent::closeSetupEditor()
{
    setupEditorWindow = nullptr;
    settings.save();
}

SetupEditorComponent* MainComponent::getSetupEditor() noexcept
{
    return setupEditorWindow != nullptr ? &setupEditorWindow->getEditor() : nullptr;
}

juce::Result MainComponent::saveUserSetup (const render::Setup& setup)
{
    const auto result = setupLibrary.saveUserSetup (setup);

    if (result.wasOk())
        selectSetup (setup.name, true);

    return result;
}

juce::Result MainComponent::renameUserSetup (const juce::String& oldName, const juce::String& newName)
{
    const bool showing = renderer.getSetupName().equalsIgnoreCase (oldName);
    const auto result = setupLibrary.renameUserSetup (oldName, newName);

    if (result.wasOk() && showing)
        selectSetup (newName, true);

    return result;
}

juce::Result MainComponent::deleteUserSetup (const juce::String& name)
{
    const auto* before = setupLibrary.getRelative (name, -1);
    const auto fallback = before != nullptr ? before->name : juce::String();
    const auto result = setupLibrary.deleteUserSetup (name);

    if (result.wasOk() && ! selectSetup (fallback, true))
        selectSetup (setupLibrary.getSetups().front().name, true);

    return result;
}

void MainComponent::setMidiInputDevice (const midi::MidiDeviceEntry& device)
{
    settings.setMidiInput (device.identifier, device.name);

    if (midiInput != nullptr)
        midiInput->setPreferredDevice (device.identifier, device.name);
}

void MainComponent::setMidiThru (bool enabled, const midi::MidiDeviceEntry& output)
{
    settings.setMidiThru (enabled, output.identifier, output.name);

    if (! demoMode)
        midiThru.configure (enabled, output);
}

midi::MidiDeviceEntry MainComponent::getChosenMidiInput()
{
    return { settings.getMidiInputName(), settings.getMidiInputIdentifier() };
}

//==============================================================================
void MainComponent::setFullscreen (bool shouldBeFullscreen)
{
    settings.setFullscreen (shouldBeFullscreen);
    fullscreenRestorePending = false;
    applyFullscreen (shouldBeFullscreen);
}

void MainComponent::applyFullscreen (bool shouldBeFullscreen)
{
    auto* window = getTopLevelComponent();

    if (window == nullptr || window == this || shouldBeFullscreen == isFullscreen())
        return;

    juce::Desktop::getInstance().setKioskModeComponent (shouldBeFullscreen ? window : nullptr, false);
    grabKeyboardFocus();
    updateOverlays();

    if (settingsWindow != nullptr)
    {
        settingsWindow->setAlwaysOnTop (shouldBeFullscreen);
        settingsWindow->toFront (false);
    }

    if (setupEditorWindow != nullptr)   // V-006
    {
        setupEditorWindow->setAlwaysOnTop (shouldBeFullscreen);
        setupEditorWindow->toFront (false);
    }
}

bool MainComponent::isFullscreen() const
{
    auto* kiosk = juce::Desktop::getInstance().getKioskModeComponent();
    return kiosk != nullptr && kiosk == getTopLevelComponent();
}

void MainComponent::setShowFps (bool shouldShow)
{
    showFps = shouldShow;
    settings.setShowFps (shouldShow);
    updateOverlays();
}

void MainComponent::setKeyRange (KeyRange newRange)
{
    keyRange = newRange;
    settings.setKeyRange (newRange);
    renderer.setKeyRange (newRange.lowestNote, newRange.highestNote);
}

//==============================================================================
bool MainComponent::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (key == juce::KeyPress (juce::KeyPress::F11Key))
    {
        setFullscreen (! isFullscreen());
        return true;
    }

    if (key == juce::KeyPress (juce::KeyPress::escapeKey) && isFullscreen())
    {
        setFullscreen (false);
        return true;
    }

    if (key == juce::KeyPress (juce::KeyPress::F3Key))
    {
        setShowFps (! showFps);
        return true;
    }

    // V-001: visual setups
    if (SetupShortcuts::next().matches (key))
    {
        cycleSetup (1);
        return true;
    }

    if (SetupShortcuts::previous().matches (key))
    {
        cycleSetup (-1);
        return true;
    }

    if (SetupShortcuts::nextGroup().matches (key))   // V-020
    {
        cycleSetupGroup();
        return true;
    }

    if (key == juce::KeyPress (juce::KeyPress::F5Key))
    {
        reloadSetups();
        return true;
    }

    if (key == juce::KeyPress (',', juce::ModifierKeys::commandModifier, 0))
    {
        openSettings();
        return true;
    }

    if (key == juce::KeyPress ('e', juce::ModifierKeys::commandModifier, 0))   // V-006
    {
        openSetupEditor();
        return true;
    }

    return false;
}

void MainComponent::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();

    if (e.mods.isPopupMenu())
        showMenu();
}

void MainComponent::parentHierarchyChanged()
{
    auto* window = getTopLevelComponent();

    if (window == keyWindow.getComponent())
        return;

    if (keyWindow != nullptr)
        keyWindow->removeKeyListener (this);

    keyWindow = window;

    if (keyWindow != nullptr)
        keyWindow->addKeyListener (this);
}

void MainComponent::showMenu()
{
    juce::PopupMenu keyRanges;

    for (auto keys : KeyRange::supportedNumKeys)
    {
        const auto range = KeyRange::fromNumKeys (keys);
        keyRanges.addItem (range.getDescription(), true, range == keyRange,
                           [this, range] { setKeyRange (range); });
    }

    // V-001: visual setups
    juce::PopupMenu setups;
    const auto currentSetup = renderer.getSetupName();

    for (const auto group : render::SetupLibrary::allGroups)   // V-020: under group headings
    {
        const auto members = setupLibrary.getGroupMembers (group);

        if (! members.empty())
            setups.addSectionHeader (render::SetupLibrary::getGroupName (group));

        for (const auto i : members)
        {
            const auto& name = setupLibrary.getSetups()[(size_t) i].name;
            setups.addItem (name, true, name == currentSetup, [this, name] { selectSetup (name, true); });
        }
    }

    setups.addSeparator();
    setups.addItem (juce::String ("Next in group\t") + SetupShortcuts::next().text, [this] { cycleSetup (1); });
    setups.addItem (juce::String ("Previous in group\t") + SetupShortcuts::previous().text, [this] { cycleSetup (-1); });
    setups.addItem (juce::String ("Next group\t") + SetupShortcuts::nextGroup().text, [this] { cycleSetupGroup(); });
    setups.addItem ("Reload from disk\tF5", [this] { reloadSetups(); });
    setups.addItem ("Open setups folder", []
    {
        const auto folder = render::SetupLibrary::getUserFolder();
        folder.createDirectory();
        folder.startAsProcess();
    });

    juce::PopupMenu menu;
    menu.addItem ("Settings...\tCtrl+,", [this] { openSettings(); });
    menu.addSubMenu ("Visual setup", setups); // V-001
    menu.addItem ("Edit setup...\tCtrl+E", [this] { openSetupEditor(); }); // V-006
    menu.addSeparator();
    menu.addItem ("Fullscreen\tF11", true, isFullscreen(), [this] { setFullscreen (! isFullscreen()); });
    menu.addItem ("Show FPS\tF3", true, showFps, [this] { setShowFps (! showFps); });
    menu.addSubMenu ("Key range", keyRanges);

    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

//==============================================================================
void MainComponent::timerCallback()
{
    if (fullscreenRestorePending && isShowing())
    {
        fullscreenRestorePending = false;
        applyFullscreen (true);
    }

    if (settingsPending && isShowing())
    {
        settingsPending = false;
        openSettings();
    }

    if (setupEditorPending && isShowing())   // V-006
    {
        setupEditorPending = false;
        openSetupEditor();
    }

    // The GL view covers this component, so mouse movement is polled rather than relying on
    // mouseMove(): the gear appears while the mouse moves over the window, then hides.
    const auto mouse = juce::Desktop::getMousePosition().toFloat();

    if (mouse != lastMousePosition)
    {
        lastMousePosition = mouse;

        if (getScreenBounds().toFloat().contains (mouse))
            lastMouseMoveTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    }

    updateOverlays();
}

void MainComponent::updateOverlays()
{
    if (! isShowing())
        return;

    constexpr int margin = 8, fpsWidth = 92, rowHeight = 24, gearSize = 28;

    // FPS
    if (showFps)
    {
        fpsOverlay.embed (*this);
        fpsOverlay.setText (juce::String (renderer.getFramesPerSecond(), 1) + " fps");
        fpsOverlay.place (*this, { margin, margin, fpsWidth, rowHeight });
        fpsOverlay.setVisible (true);
    }
    else if (fpsOverlay.isEmbedded())
    {
        fpsOverlay.unembed();
    }

    // V-001: the setup's name for a moment after a switch, centred at the top.
    if (juce::Time::getMillisecondCounterHiRes() * 0.001 < setupToastUntil)
    {
        setupOverlay.embed (*this);
        setupOverlay.setText (getSetupToastText());   // V-020
        const auto toastWidth = juce::jmin (setupOverlay.getIdealWidth(), getWidth() - 2 * margin);
        setupOverlay.place (*this, { (getWidth() - toastWidth) / 2, margin, toastWidth, rowHeight });
        setupOverlay.setVisible (true);
    }
    else if (setupOverlay.isEmbedded())
    {
        setupOverlay.unembed();
    }

    // Settings gear: only while the mouse is moving over the window (or hovering the gear).
    const auto now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const auto gearWanted = (now - lastMouseMoveTime) < gearHideDelaySeconds
                         || (gearOverlay.isEmbedded() && gearOverlay.isMouseOver());

    if (gearWanted)
    {
        gearOverlay.embed (*this);
        gearOverlay.place (*this, { getWidth() - margin - gearSize, margin, gearSize, gearSize });
        gearOverlay.setVisible (true);
    }
    else if (gearOverlay.isEmbedded())
    {
        gearOverlay.unembed();
    }
}
} // namespace glitter
