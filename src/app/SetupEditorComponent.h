#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "app/ParamRow.h"
#include "render/Setup.h"

#include <functional>
#include <memory>
#include <vector>

namespace glitter
{
class MainComponent;

/** V-006: the setup editor. Edits a working copy of the setup on screen:

    - General: note speed, spark amount, glow on/off, amount, size and colour keeping (V-008).
    - Colours: every Theme colour (each a swatch that opens a colour wheel), note colouring
      (every mode, drift included), split note, drift and hue-wheel fields (V-009), glow
      threshold / strength.
    - Keyboard: show it, key lighting, glow above keys, key colours (the "keyboard" entry).
    - Layers, back to front: on/off, above-keyboard, move up / down, remove, and every
      parameter of the layer type, generated from its ParamSpecs (so new layer types are
      editable without changes here); "Add layer" at the end.

    Every change is shown live (MainComponent::previewSetup, at most ~30 times a second).
    Buttons: Duplicate, Save (a built-in asks for a new name), Rename and Delete (user
    setups only; delete asks first), Revert. Switching setups (here, F6 or the menu) drops
    unsaved changes; this editor asks first where it can.

    runCommand() drives it like a user would, for testing (EditorScript). Message thread. */
class SetupEditorComponent final : public juce::Component,
                                   private juce::Timer
{
public:
    explicit SetupEditorComponent (MainComponent& owner);
    ~SetupEditorComponent() override;

    bool hasUnsavedChanges() const noexcept   { return dirty; }

    /** Window close: asks about unsaved changes; calls `close` when it may go. */
    void askToClose (std::function<void()> close);

    /** One test command, e.g. "set layer2.bursts 2", "duplicate My setup", "save". See
        EditorScript.h. Returns an error message, or empty if it worked. */
    juce::String runCommand (const juce::String& command);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Body;   // the scrolled content

    void timerCallback() override;

    void load (const juce::String& setupName);   // from the library, discarding edits
    void rebuild();                               // controls from `working`
    void edited (bool structure = false);         // working changed: show it live
    void updateButtons();
    void chooseSetup (const juce::String& name);

    void duplicateClicked();
    void saveClicked (std::function<void()> afterSave = {});
    void renameClicked();
    void deleteClicked();
    void revertClicked();

    bool saveAs (const juce::String& newName);    // a new user setup from `working`
    bool saveInPlace();
    bool renameTo (const juce::String& newName);
    void deleteCurrent();

    void askForName (const juce::String& title, const juce::String& suggestion, std::function<bool (const juce::String&)> use);
    juce::String suggestName (const juce::String& base) const;
    void showError (const juce::String& message);

    render::SetupLayer& keyboardEntry();
    ParamRow* findRow (const juce::String& id);

    MainComponent& owner;
    render::Setup working;          // what is on screen
    juce::String loadedName;        // library name `working` came from
    bool dirty = false, applyPending = false;
    bool scripting = false;         // runCommand(): no dialogs

    juce::Label setupLabel { {}, "Setup" };
    juce::ComboBox setupBox;
    juce::StringArray listedNames;
    juce::TextButton duplicateButton { "Duplicate" }, saveButton { "Save" }, renameButton { "Rename" },
                     deleteButton { "Delete" }, revertButton { "Revert" };
    juce::Label status;

    std::unique_ptr<Body> body;
    juce::Viewport viewport;
    std::unique_ptr<juce::AlertWindow> dialog;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SetupEditorComponent)
};
} // namespace glitter
