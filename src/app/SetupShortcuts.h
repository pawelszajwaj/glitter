#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace glitter
{
/** The keys that switch visual setups (V-020): the only place that names them, so a key and
    the text shown for it in the menu and the settings can't drift apart. */
struct SetupShortcuts
{
    struct Shortcut
    {
        int keyCode;
        int modifiers;
        const char* text;

        bool matches (const juce::KeyPress& key) const
        {
            return key == juce::KeyPress (keyCode, juce::ModifierKeys (modifiers), 0);
        }
    };

    static Shortcut next()       { return { juce::KeyPress::F6Key, juce::ModifierKeys::noModifiers, "F6" }; }
    static Shortcut previous()   { return { juce::KeyPress::F6Key, juce::ModifierKeys::shiftModifier, "Shift+F6" }; }
    static Shortcut nextGroup()  { return { juce::KeyPress::F6Key, juce::ModifierKeys::ctrlModifier, "Ctrl+F6" }; }
};
} // namespace glitter
