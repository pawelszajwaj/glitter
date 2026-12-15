#include "MainComponent.h"

#include "core/DemoNoteSource.h"
#include "midi/MidiInputSource.h"

namespace glitter
{
MainComponent::MainComponent (const AppOptions& options)
{
    setOpaque (true);
    setSize (1280, 720);
    setWantsKeyboardFocus (true);

    renderer.attachTo (*this);

    noteFanout.add (noteQueue);

    if (options.demo)
        noteSource = std::make_unique<DemoNoteSource>();
    else
        noteSource = std::make_unique<midi::MidiInputSource>();

    noteSource->start (noteFanout);

    gearOverlay.onClick = [this] { showMenu(); };

    // Show the gear for a few seconds after launch, so it can be found.
    lastMouseMoveTime = juce::Time::getMillisecondCounterHiRes() * 0.001 + gearHideDelaySeconds;

    startTimerHz (overlayTimerHz);
}

MainComponent::~MainComponent()
{
    stopTimer();
    setFullscreen (false);

    if (keyWindow != nullptr)
        keyWindow->removeKeyListener (this);

    fpsOverlay.unembed();
    gearOverlay.unembed();

    if (noteSource != nullptr)
        noteSource->stop();

    renderer.detach();
}

//==============================================================================
void MainComponent::setFullscreen (bool shouldBeFullscreen)
{
    auto* window = getTopLevelComponent();

    if (window == nullptr || window == this || shouldBeFullscreen == isFullscreen())
        return;

    juce::Desktop::getInstance().setKioskModeComponent (shouldBeFullscreen ? window : nullptr, false);
    grabKeyboardFocus();
    updateOverlays();
}

bool MainComponent::isFullscreen() const
{
    auto* kiosk = juce::Desktop::getInstance().getKioskModeComponent();
    return kiosk != nullptr && kiosk == getTopLevelComponent();
}

void MainComponent::setShowFps (bool shouldShow)
{
    showFps = shouldShow;
    updateOverlays();
}

void MainComponent::setKeyRange (KeyRange newRange)
{
    keyRange = newRange;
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
    menu.addItem ("Fullscreen\tF11", true, isFullscreen(), [this] { setFullscreen (! isFullscreen()); });
    menu.addItem ("Show FPS\tF3", true, showFps, [this] { setShowFps (! showFps); });
    menu.addSubMenu ("Key range", keyRanges);

    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

//==============================================================================
void MainComponent::timerCallback()
{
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
