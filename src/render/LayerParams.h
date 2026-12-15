#pragma once

#include <juce_core/juce_core.h>

#include "Rgba.h"

#include <vector>

namespace glitter::render
{
/** What kind of value a layer parameter holds. In JSON: number, colour ([r,g,b,a] or
    "#RRGGBB(AA)"), toggle (true/false), choice (one of a list of names) and file (a path
    string, e.g. a background picture; empty = none). */
enum class ParamType
{
    number,
    colour,
    toggle,
    choice,
    file      // V-006
};

/** Declares one parameter of a layer type (V-001): its JSON key, type, default and range.
    A layer type lists its ParamSpecs when it is registered (see LayerRegistry.h); the
    setup editor (V-006) builds its controls from them. Logic only.
*/
struct ParamSpec
{
    juce::String name;                    // JSON key, camelCase, e.g. "width"
    juce::String label;                   // shown in the editor, e.g. "Trail width"
    ParamType type = ParamType::number;
    float defaultValue = 0.0f;            // number; toggle 0 / 1; choice: index
    float minValue = 0.0f;                // number only
    float maxValue = 1.0f;                // number only
    Rgba defaultColour;                   // colour only
    juce::StringArray choices;            // choice only, e.g. { "gradient", "flat" }
    juce::String fileFilter;              // file only: wildcards for the file picker, e.g. "*.png;*.jpg"

    static ParamSpec number (juce::String name, juce::String label, float defaultValue, float minValue, float maxValue);
    static ParamSpec colour (juce::String name, juce::String label, Rgba defaultValue);
    static ParamSpec toggle (juce::String name, juce::String label, bool defaultValue);
    static ParamSpec choice (juce::String name, juce::String label, juce::StringArray choices, int defaultIndex);
    static ParamSpec file (juce::String name, juce::String label, juce::String fileFilter);   // V-006; default: empty
};

using ParamSpecs = std::vector<ParamSpec>;

/** A layer's parameter values, resolved against its ParamSpecs: every declared parameter
    is present, with its default where the setup gave none (or gave a value of the wrong
    type), numbers clamped to their range. Unknown names in the setup are ignored.

    Built off the GL thread when a setup is applied; the layer reads it in
    RenderLayer::applyParams() and copies what it needs into its own members. The getters
    don't allocate (they compare names), but they are not meant for every frame.
*/
class LayerParams
{
public:
    LayerParams() = default;

    /** `values` is the setup's "params" object for the layer (name -> JSON value). */
    static LayerParams resolve (const ParamSpecs& specs, const juce::NamedValueSet& values);

    /** The value of a declared parameter; `fallback` if no parameter has that name or it is
        of another type (a bug in the layer: jasserts in Debug). */
    float getNumber (const char* name, float fallback = 0.0f) const noexcept;
    Rgba getColour (const char* name, Rgba fallback = {}) const noexcept;
    bool getToggle (const char* name, bool fallback = false) const noexcept;
    int getChoice (const char* name, int fallback = 0) const noexcept;

    /** A file parameter's path (empty = none). Returns a reference: copying the String
        into a member only bumps a reference count, so this is fine in applyParams(). */
    const juce::String& getFile (const char* name) const noexcept;   // V-006

    /** name -> JSON value; choices are written as their names. */
    juce::NamedValueSet toNamedValues() const;

    int size() const noexcept { return (int) values.size(); }

private:
    struct Value
    {
        juce::String name;
        ParamType type = ParamType::number;
        float number = 0.0f;   // number, toggle (0 / 1), choice index
        Rgba colour;
        juce::String choiceName;   // choice: the chosen name; file: the path
    };

    std::vector<Value> values;

    const Value* find (const char* name, ParamType type) const noexcept;
};
} // namespace glitter::render
