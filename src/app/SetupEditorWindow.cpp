#include "SetupEditorWindow.h"

#include "app/SetupEditorComponent.h"

namespace glitter
{
SetupEditorWindow::SetupEditorWindow (std::unique_ptr<SetupEditorComponent> content)
    : DocumentWindow ("Glitter - Edit setup", juce::Colour (0xff14171f), DocumentWindow::closeButton),
      editor (std::move (content))
{
    setUsingNativeTitleBar (true);
    setContentNonOwned (editor.get(), true);
    setResizable (true, false);

    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const auto screenHeight = display != nullptr ? (int) display->userBounds.getHeight() : 800;
    setResizeLimits (460, 360, 1400, 4000);
    centreWithSize (getWidth(), juce::jmin (getHeight(), screenHeight - 80));
}

SetupEditorWindow::~SetupEditorWindow()
{
    clearContentComponent();
}

void SetupEditorWindow::closeButtonPressed()
{
    editor->askToClose ([safeThis = SafePointer<SetupEditorWindow> (this)]
    {
        if (safeThis != nullptr && safeThis->onCloseRequested)
            safeThis->onCloseRequested();
    });
}
} // namespace glitter
