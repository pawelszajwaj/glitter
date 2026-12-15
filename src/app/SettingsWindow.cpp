#include "SettingsWindow.h"

#include "SettingsComponent.h"

namespace glitter
{
SettingsWindow::SettingsWindow (std::unique_ptr<SettingsComponent> content)
    : DocumentWindow ("Glitter Settings", juce::Colour (0xff14171f), DocumentWindow::closeButton),
      settings (std::move (content))
{
    setUsingNativeTitleBar (true);

    viewport.setViewedComponent (settings.get(), false);
    viewport.setScrollBarsShown (true, false);

    const auto contentWidth = settings->getWidth() + viewport.getScrollBarThickness();
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const auto screenHeight = display != nullptr ? (int) display->userBounds.getHeight() : 800;
    viewport.setSize (contentWidth, juce::jmin (settings->getIdealHeight(), screenHeight - 80));

    setContentNonOwned (&viewport, true);
    setResizable (false, false);
}

SettingsWindow::~SettingsWindow()
{
    clearContentComponent();
    viewport.setViewedComponent (nullptr, false);
}

void SettingsWindow::closeButtonPressed()
{
    if (onCloseRequested)
        onCloseRequested();
}
} // namespace glitter
