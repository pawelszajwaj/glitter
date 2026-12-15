#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace glitter
{
class SetupEditorComponent;

/** V-006: resizable top-level window holding the SetupEditorComponent. Closing it asks
    about unsaved changes first, then calls onCloseRequested; the owner deletes the window. */
class SetupEditorWindow final : public juce::DocumentWindow
{
public:
    explicit SetupEditorWindow (std::unique_ptr<SetupEditorComponent> editor);
    ~SetupEditorWindow() override;

    SetupEditorComponent& getEditor() noexcept   { return *editor; }

    std::function<void()> onCloseRequested;

    void closeButtonPressed() override;

private:
    std::unique_ptr<SetupEditorComponent> editor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SetupEditorWindow)
};
} // namespace glitter
