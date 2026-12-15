#include "PluginEditorWindow.h"

namespace glitter::audio
{
PluginEditorWindow::PluginEditorWindow (juce::AudioPluginInstance& plugin, std::function<void()> onCloseRequested)
    : DocumentWindow (plugin.getName(), juce::Colours::black,
                      DocumentWindow::minimiseButton | DocumentWindow::closeButton),
      onClose (std::move (onCloseRequested))
{
    setUsingNativeTitleBar (true);

    juce::AudioProcessorEditor* editor = plugin.createEditorAndMakeActive();

    if (editor == nullptr)
        editor = new juce::GenericAudioProcessorEditor (plugin);

    setContentOwned (editor, true);
    setResizable (editor->isResizable(), false);
    centreWithSize (getWidth(), getHeight());
    setVisible (true);
}

PluginEditorWindow::~PluginEditorWindow()
{
    clearContentComponent(); // deletes the editor while the plugin is still alive
}

void PluginEditorWindow::closeButtonPressed()
{
    if (onClose != nullptr)
        onClose();
}
} // namespace glitter::audio
