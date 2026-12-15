#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace glitter
{
class SettingsComponent;

/** Top-level window holding the SettingsComponent (scrollable if the screen is short).
    Closing it calls onCloseRequested; the owner then deletes the window. */
class SettingsWindow final : public juce::DocumentWindow
{
public:
    explicit SettingsWindow (std::unique_ptr<SettingsComponent> content);
    ~SettingsWindow() override;

    std::function<void()> onCloseRequested;

    void closeButtonPressed() override;

private:
    std::unique_ptr<SettingsComponent> settings;
    juce::Viewport viewport;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SettingsWindow)
};
} // namespace glitter
