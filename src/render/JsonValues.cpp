#include "JsonValues.h"

#include <charconv>
#include <cmath>

namespace glitter::render::json
{
juce::var fromFloat (float value)
{
    if (! std::isfinite (value))
        return 0.0;

    // Shortest text that reads back as the same float, then that text as a double, so the
    // JSON writer (which prints doubles in their shortest form) writes it unchanged.
    char text[32] = {};
    const auto result = std::to_chars (text, text + sizeof (text) - 1, value);
    *result.ptr = 0;
    return juce::String (text).getDoubleValue();
}

float toFloat (const juce::var& v, float fallback, float minValue, float maxValue)
{
    double d = 0.0;

    if (v.isInt() || v.isInt64() || v.isDouble() || v.isBool())
    {
        d = (double) v;
    }
    else if (v.isString() && v.toString().trim().containsOnly ("0123456789.-+eE") && v.toString().isNotEmpty())
    {
        d = v.toString().getDoubleValue();
    }
    else
    {
        return fallback;
    }

    if (! std::isfinite (d))
        return fallback;

    return juce::jlimit (minValue, maxValue, (float) d);
}

bool toBool (const juce::var& v, bool fallback)
{
    if (v.isBool() || v.isInt() || v.isInt64() || v.isDouble())
        return (bool) v;

    if (v.isString())
    {
        const auto s = v.toString().trim();

        if (s.equalsIgnoreCase ("true") || s.equalsIgnoreCase ("on") || s == "1")   return true;
        if (s.equalsIgnoreCase ("false") || s.equalsIgnoreCase ("off") || s == "0") return false;
    }

    return fallback;
}

juce::var fromColour (Rgba c)
{
    juce::Array<juce::var> a;
    a.add (fromFloat (c.r), fromFloat (c.g), fromFloat (c.b), fromFloat (c.a));
    return a;
}

bool toColour (const juce::var& v, Rgba& out)
{
    if (const auto* array = v.getArray())
    {
        if (array->size() != 3 && array->size() != 4)
            return false;

        float c[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

        for (int i = 0; i < array->size(); ++i)
        {
            const auto& item = array->getReference (i);

            if (! (item.isInt() || item.isInt64() || item.isDouble()))
                return false;

            c[i] = toFloat (item, 0.0f, 0.0f, 1.0f);
        }

        out = { c[0], c[1], c[2], c[3] };
        return true;
    }

    if (v.isString())
    {
        auto s = v.toString().trim();

        if (! s.startsWithChar ('#'))
            return false;

        s = s.substring (1);

        if ((s.length() != 6 && s.length() != 8) || ! s.containsOnly ("0123456789abcdefABCDEF"))
            return false;

        const auto channel = [&s] (int i) { return (float) s.substring (i * 2, i * 2 + 2).getHexValue32() / 255.0f; };
        out = { channel (0), channel (1), channel (2), s.length() == 8 ? channel (3) : 1.0f };
        return true;
    }

    return false;
}
} // namespace glitter::render::json
