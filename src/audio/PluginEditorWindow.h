#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>

namespace glitter::audio
{
/** A top-level window showing a hosted plugin's own editor (A-003).

    Owns the editor; the engine owns the window and must delete it before the plugin.
    Pressing close calls onCloseRequested (the engine then saves the plugin state and
    deletes the window).
*/
class PluginEditorWindow final : public juce::DocumentWindow
{
public:
    PluginEditorWindow (juce::AudioPluginInstance& plugin, std::function<void()> onCloseRequested);
    ~PluginEditorWindow() override;

    void closeButtonPressed() override;

private:
    std::function<void()> onClose;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditorWindow)
};
} // namespace glitter::audio
