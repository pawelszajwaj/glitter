#pragma once

#include <juce_core/juce_core.h>

#include "LayerParams.h"

#include <vector>

namespace glitter::render
{
class RenderLayer;

/** One kind of layer a setup can use, e.g. "trails". */
struct LayerType
{
    /** Returns a new layer; the caller owns it. Called off the GL thread. (A plain pointer,
        so this header stays usable without the GL headers, e.g. in unit tests.) */
    using Factory = RenderLayer* (*)();

    juce::String id;            // what setups write in "type"; lower camelCase, never renamed
    juce::String displayName;   // for the editor, e.g. "Note trails"
    ParamSpecs params;          // what the layer reads in RenderLayer::applyParams()
    Factory create = nullptr;

    /** The type for a RenderLayer subclass with a default constructor and a static
        `ParamSpecs getParamSpecs()`. */
    template <typename LayerClass>
    static LayerType of (juce::String id, juce::String displayName)
    {
        return { std::move (id), std::move (displayName), LayerClass::getParamSpecs(),
                 [] () -> RenderLayer* { return new LayerClass(); } };
    }
};

/** Every layer type, by id (V-001). A setup names its layers by type id; the Renderer
    creates them through this registry, so a new layer type needs no change to the
    Renderer. See docs/SETUPS.md.

    Layer types register themselves at static-initialisation time, one line in the layer's
    own .cpp (so parallel workers never edit a shared list):

        const LayerRegistration registration { LayerType::of<NoteTrailLayer> ("trails", "Note trails") };

    (in an anonymous namespace).

    After start-up the registry is read-only, so any thread may read it.
    Logic only (no GL): tests use their own LayerRegistry instance.
*/
class LayerRegistry
{
public:
    /** The app-wide registry the Renderer uses. */
    static LayerRegistry& getInstance();

    /** Adds a type. Returns false (and jasserts) if the id is empty or already taken. */
    bool add (LayerType type);

    /** The type with this id (exact match), or nullptr. */
    const LayerType* find (const juce::String& id) const noexcept;

    /** Every type id, in registration order. */
    juce::StringArray getTypeIds() const;

    int size() const noexcept { return (int) types.size(); }

private:
    std::vector<LayerType> types;
};

/** Registers a layer type with LayerRegistry::getInstance() when constructed. Use as a
    static object in the layer's .cpp. */
struct LayerRegistration
{
    explicit LayerRegistration (LayerType type);
};
} // namespace glitter::render
