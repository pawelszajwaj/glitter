#include "LayerParams.h"

#include "JsonValues.h"

namespace glitter::render
{
ParamSpec ParamSpec::number (juce::String name, juce::String label, float defaultValue, float minValue, float maxValue)
{
    jassert (minValue <= defaultValue && defaultValue <= maxValue);
    ParamSpec s;
    s.name = std::move (name);
    s.label = std::move (label);
    s.type = ParamType::number;
    s.defaultValue = defaultValue;
    s.minValue = minValue;
    s.maxValue = maxValue;
    return s;
}

ParamSpec ParamSpec::colour (juce::String name, juce::String label, Rgba defaultValue)
{
    ParamSpec s;
    s.name = std::move (name);
    s.label = std::move (label);
    s.type = ParamType::colour;
    s.defaultColour = defaultValue;
    return s;
}

ParamSpec ParamSpec::toggle (juce::String name, juce::String label, bool defaultValue)
{
    ParamSpec s;
    s.name = std::move (name);
    s.label = std::move (label);
    s.type = ParamType::toggle;
    s.defaultValue = defaultValue ? 1.0f : 0.0f;
    s.maxValue = 1.0f;
    return s;
}

ParamSpec ParamSpec::choice (juce::String name, juce::String label, juce::StringArray choices, int defaultIndex)
{
    jassert (juce::isPositiveAndBelow (defaultIndex, choices.size()));
    ParamSpec s;
    s.name = std::move (name);
    s.label = std::move (label);
    s.type = ParamType::choice;
    s.defaultValue = (float) defaultIndex;
    s.maxValue = (float) juce::jmax (0, choices.size() - 1);
    s.choices = std::move (choices);
    return s;
}

ParamSpec ParamSpec::file (juce::String name, juce::String label, juce::String filter)
{
    ParamSpec s;
    s.name = std::move (name);
    s.label = std::move (label);
    s.type = ParamType::file;
    s.fileFilter = std::move (filter);
    return s;
}

//==============================================================================
LayerParams LayerParams::resolve (const ParamSpecs& specs, const juce::NamedValueSet& given)
{
    LayerParams result;
    result.values.reserve (specs.size());

    for (const auto& spec : specs)
    {
        Value v;
        v.name = spec.name;
        v.type = spec.type;
        v.number = spec.defaultValue;
        v.colour = spec.defaultColour;

        const auto* raw = given.getVarPointer (juce::Identifier (spec.name));

        if (raw != nullptr)
        {
            switch (spec.type)
            {
                case ParamType::number:
                    v.number = json::toFloat (*raw, spec.defaultValue, spec.minValue, spec.maxValue);
                    break;

                case ParamType::colour:
                    json::toColour (*raw, v.colour);
                    break;

                case ParamType::toggle:
                    v.number = json::toBool (*raw, spec.defaultValue != 0.0f) ? 1.0f : 0.0f;
                    break;

                case ParamType::choice:
                {
                    // By name (case-insensitive), or by index.
                    const auto byName = raw->isString() ? spec.choices.indexOf (raw->toString().trim(), true) : -1;

                    if (byName >= 0)
                        v.number = (float) byName;
                    else if (raw->isInt() || raw->isInt64() || raw->isDouble())
                        v.number = (float) juce::jlimit (0, juce::jmax (0, spec.choices.size() - 1), (int) *raw);

                    break;
                }

                case ParamType::file:
                    if (raw->isString())
                        v.choiceName = raw->toString().trim();

                    break;
            }
        }

        if (spec.type == ParamType::choice)
            v.choiceName = spec.choices[(int) v.number];

        result.values.push_back (std::move (v));
    }

    return result;
}

const LayerParams::Value* LayerParams::find (const char* name, ParamType type) const noexcept
{
    for (const auto& v : values)
    {
        if (v.name == name)
        {
            jassert (v.type == type);   // asked for the wrong type: check the layer's ParamSpecs
            return v.type == type ? &v : nullptr;
        }
    }

    jassertfalse;   // not declared in the layer's ParamSpecs
    return nullptr;
}

float LayerParams::getNumber (const char* name, float fallback) const noexcept
{
    const auto* v = find (name, ParamType::number);
    return v != nullptr ? v->number : fallback;
}

Rgba LayerParams::getColour (const char* name, Rgba fallback) const noexcept
{
    const auto* v = find (name, ParamType::colour);
    return v != nullptr ? v->colour : fallback;
}

bool LayerParams::getToggle (const char* name, bool fallback) const noexcept
{
    const auto* v = find (name, ParamType::toggle);
    return v != nullptr ? v->number != 0.0f : fallback;
}

const juce::String& LayerParams::getFile (const char* name) const noexcept
{
    static const juce::String none;
    const auto* v = find (name, ParamType::file);
    return v != nullptr ? v->choiceName : none;
}

int LayerParams::getChoice (const char* name, int fallback) const noexcept
{
    const auto* v = find (name, ParamType::choice);
    return v != nullptr ? (int) v->number : fallback;
}

juce::NamedValueSet LayerParams::toNamedValues() const
{
    juce::NamedValueSet out;

    for (const auto& v : values)
    {
        const juce::Identifier id (v.name);

        switch (v.type)
        {
            case ParamType::number: out.set (id, json::fromFloat (v.number)); break;
            case ParamType::colour: out.set (id, json::fromColour (v.colour)); break;
            case ParamType::toggle: out.set (id, v.number != 0.0f); break;
            case ParamType::choice: out.set (id, v.choiceName); break;
            case ParamType::file:   out.set (id, v.choiceName); break;
        }
    }

    return out;
}
} // namespace glitter::render
