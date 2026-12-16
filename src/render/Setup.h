#pragma once

#include <juce_core/juce_core.h>

#include "RenderSettings.h"
#include "Theme.h"

#include <vector>

namespace glitter::render
{
/** One layer in a setup: which layer type, whether it is on, where it is drawn, and its
    parameter values as given (name -> JSON value). The values are resolved against the
    type's ParamSpecs (defaults, ranges) only when the setup is applied, so a setup keeps
    whatever it was given, even for a layer type this build doesn't know. */
struct SetupLayer
{
    juce::String type;              // a LayerRegistry id, e.g. "trails"
    bool enabled = true;            // off = kept in the setup, not drawn
    bool overlay = false;           // false: scene (drawn under the keyboard, glows);
                                    // true: drawn sharp on top of the keyboard, no glow
    juce::NamedValueSet params;     // only what differs from the defaults is needed

    bool operator== (const SetupLayer&) const = default;
};

/** A named, saveable visual preset (V-001): which layers are drawn, in what order, with
    which parameters, plus the colours (Theme) and the look fields of RenderSettings.
    VSync is not part of a setup.

    Stored as JSON (docs/SETUPS.md has the format). Reading is forgiving: unknown keys are
    ignored, missing keys and values of the wrong type take the defaults, numbers are
    clamped. A default-constructed Setup is the Midnight look (minus the name).

    Built-in setups are compiled in (BuiltInSetups.h); user setups are *.json files in
    SetupLibrary::getUserFolder(). Renderer::setSetup() switches to one live.
    Logic only (no GL).
*/
struct Setup
{
    static constexpr int formatVersion = 1;

    juce::String name;
    juce::String description;

    // RenderSettings look fields (everything but vsync); defaults = RenderSettings defaults.
    float noteSpeed = RenderSettings().noteSpeed;
    float particleAmount = RenderSettings().particleAmount;
    bool bloom = RenderSettings().bloom;
    float bloomAmount = RenderSettings().bloomAmount;
    float bloomRadius = RenderSettings().bloomRadius;             // V-008
    float bloomCompression = RenderSettings().bloomCompression;   // V-008
    float bloomReact = RenderSettings().bloomReact;               // V-013

    Theme theme = Theme::midnight();

    /** Back to front. Default: background, trails, particles. */
    std::vector<SetupLayer> layers = getDefaultLayers();

    static std::vector<SetupLayer> getDefaultLayers();

    /** Copies the look fields and theme into `settings`, leaving vsync alone. */
    void applyTo (RenderSettings& settings) const;

    bool operator== (const Setup&) const = default;

    //==============================================================================
    juce::var toVar() const;
    juce::String toJson() const;

    /** Reads a setup from parsed JSON. Fails only if `v` is not a JSON object. */
    static juce::Result fromVar (const juce::var& v, Setup& out);

    /** Parses JSON text. Fails if it isn't valid JSON or not an object. */
    static juce::Result fromJson (const juce::String& text, Setup& out);

    /** Reads a .json file. A setup without a "name" is named after the file. */
    static juce::Result loadFrom (const juce::File& file, Setup& out);

    /** Writes this setup as JSON (creating the folder if needed). */
    juce::Result saveTo (const juce::File& file) const;
};
} // namespace glitter::render
