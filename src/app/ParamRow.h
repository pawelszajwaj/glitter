#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "app/ColourSwatch.h"
#include "render/LayerParams.h"

#include <functional>
#include <memory>

namespace glitter
{
/** V-006: one editable value in the setup editor: a label and the control for its type,
    built from a render::ParamSpec (slider for numbers, toggle, dropdown for choices, colour
    swatch with a colour wheel, file field with Browse / Clear).

    Values go in and out as JSON values, the way setups store them: number = double,
    toggle = bool, choice = the choice's name, colour = [r, g, b, a], file = path string.
    The component ID is the row's key (e.g. "layer2.bursts"); setFromText() sets the value
    from text as a user would (used by the editor script). Message thread. */
class ParamRow final : public juce::Component
{
public:
    explicit ParamRow (const render::ParamSpec& spec, const juce::String& id);

    void setValue (const juce::var& value, juce::NotificationType);
    juce::var getValue() const;

    /** Sets the value from text: a number, on/off/true/false, a choice's name, a colour as
        #RRGGBB(AA), or a path. Notifies like a user edit. False if the text doesn't fit. */
    bool setFromText (const juce::String& text);

    std::function<void (const juce::var&)> onChange;

    /** Colour rows: opens the colour wheel, as a click on the swatch does. */
    void openColourWheel()   { if (spec.type == render::ParamType::colour) swatch.openWheel(); }

    void resized() override;

    static constexpr int rowHeight = 28;

private:
    render::ParamSpec spec;
    juce::Label label;
    juce::Slider slider;
    juce::ToggleButton toggle;
    juce::ComboBox choice;
    ColourSwatch swatch;
    juce::TextEditor fileEditor;
    juce::TextButton browseButton { "Browse..." }, clearButton { "Clear" };
    std::unique_ptr<juce::FileChooser> chooser;

    void notify();
    void browse();
};
} // namespace glitter
