#include "MainComponent.h"

#include "app/SettingsComponent.h"
#include "app/SettingsWindow.h"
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

    keyRange = settings.getKeyRange();
    setKeyRange (keyRange);
    showFps = settings.getShowFps();
    fullscreenRestorePending = settings.getFullscreen();
    settingsPending = options.openSettings;

    gearOverlay.onClick = [this] { openSettings(); };

    // Show the gear for a few seconds after launch, so it can be found.
    lastMouseMoveTime = juce::Time::getMillisecondCounterHiRes() * 0.001 + gearHideDelaySeconds;

    startTimerHz (overlayTimerHz);
}

MainComponent::~MainComponent()
{
    stopTimer();
    settingsWindow = nullptr;
    applyFullscreen (false); // leave kiosk mode without changing the saved setting

    if (keyWindow != nullptr)
        keyWindow->removeKeyListener (this);

    fpsOverlay.unembed();
    gearOverlay.unembed();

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
    return nullptr; // Lane A: the audio engine's settings component goes here (A-001..A-003)
}

std::unique_ptr<juce::Component> MainComponent::createVisualsSettings()
{
    return nullptr; // Lane B: controls for render::RenderSettings / render::Theme (B-004, B-005)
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
    // The renderer has no key-range API yet (KeyboardLayout is Lane B's, GL thread only).
    // Requested from Lane B: render::Renderer::setKeyRange (lowestNote, highestNote).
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

    if (key == juce::KeyPress (',', juce::ModifierKeys::commandModifier, 0))
    {
        openSettings();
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

    juce::PopupMenu menu;
    menu.addItem ("Settings...\tCtrl+,", [this] { openSettings(); });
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
