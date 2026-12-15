#include "LayerRegistry.h"

namespace glitter::render
{
LayerRegistry& LayerRegistry::getInstance()
{
    static LayerRegistry instance;   // built on first use: safe from other static initialisers
    return instance;
}

bool LayerRegistry::add (LayerType type)
{
    if (type.id.isEmpty() || find (type.id) != nullptr || type.create == nullptr)
    {
        jassertfalse;   // empty or duplicate layer type id, or no factory
        return false;
    }

    types.push_back (std::move (type));
    return true;
}

const LayerType* LayerRegistry::find (const juce::String& id) const noexcept
{
    for (const auto& t : types)
        if (t.id == id)
            return &t;

    return nullptr;
}

juce::StringArray LayerRegistry::getTypeIds() const
{
    juce::StringArray ids;

    for (const auto& t : types)
        ids.add (t.id);

    return ids;
}

LayerRegistration::LayerRegistration (LayerType type)
{
    LayerRegistry::getInstance().add (std::move (type));
}
} // namespace glitter::render
