// Sanzo Wada's colour combinations (orders 601 - 948, V-023). See WadaSetups.h.
//
// How a combination becomes a look:
//   - Background: its own dark colour if it has one, turned down; else a very dark version of a
//     colour that is too dim for notes.
//   - Notes and keys: never more than two colours (user rule: Glitter can't know which hand
//     plays, so more would be arbitrary). Of three or four bright ones, the two that differ most.
//   - Light line along the keys: a colour the notes don't use, if one is bright enough.
//   - Colours are brightened by half a stop at most, so they stay recognisable.

#include "WadaSetups.h"

#include "JsonValues.h"
#include "WadaColours.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace glitter::render
{
namespace
{
/** The user's favourites, by number in the book. To add or remove one, change only this list
    (and the same list in tests/WadaSetupTests.cpp): the setup moves between the groups. */
constexpr std::array favourites { 1, 2, 117, 128, 139, 147, 181, 183, 189, 193, 202, 218, 309, 337 };

constexpr int firstOrder = 600;   // + the combination's number

constexpr int firstTriple = 1 + (int) wada::pairs.size();
constexpr int firstQuad = firstTriple + (int) wada::triples.size();
static_assert (firstQuad + (int) wada::quads.size() == WadaSetups::numCombinations + 1);

// Night Prelude's look (CalmSetups.cpp). The colours and the light line's colour are set per combination.
constexpr auto sharedLook = R"({
  "glitterSetup": 1,
  "noteSpeed": 285,
  "particleAmount": 1.6,
  "bloom": true, "bloomAmount": 0.65, "bloomRadius": 0.6, "bloomCompression": 1.0, "bloomReact": 0.3,
  "theme": { "base": "Midnight", "driftStops": 2, "driftSeconds": 45, "driftReact": 0.0, "keyBed": "#000000",
             "whiteKeyTop": "#96A0B2", "whiteKeyBottom": "#64708E", "blackKeyTop": "#16171C", "blackKeyBottom": "#040405" },
  "layers": [
    { "type": "background", "params": { "style": "gradient" } },
    { "type": "glassNotes", "params": { "width": 0.75, "corner": 0.35, "rim": 1.3, "rimWidth": 1.5, "fill": 0.55, "halo": 0.45,
                                        "fadeZone": 0.12, "fadeTime": 4.0, "noFade": true, "pedal": "off",
                                        "velocitySize": 0.0, "velocityBrightness": 0.2 } },
    { "type": "dust", "params": { "amount": 3.0, "size": 0.9, "brightness": 2.6, "life": 5.0, "rise": 65, "curl": 1.2, "sway": 0.4,
                                  "twinkle": 0.6, "heldColumn": true, "react": 0.8, "wisp": 0.85, "sparkle": 0.5, "trail": 0.6,
                                  "streaks": 0.35, "haze": 0.5, "colourLag": 0 } },
    { "type": "keyboard", "params": { "rim": true, "rimStrength": 1.5, "rimReact": 0.5, "keyGlowStyle": "glow", "glowStrength": 0.8,
                                      "releaseEasing": true, "releaseFade": 0.6 } }
  ]
})";

//==============================================================================
// Colour maths, on 8-bit sRGB colours as in the data.

struct LinearRgb { double r, g, b; };

double toLinear (double c)    { return c <= 0.04045 ? c / 12.92 : std::pow ((c + 0.055) / 1.055, 2.4); }
double fromLinear (double c)  { return c <= 0.0031308 ? c * 12.92 : 1.055 * std::pow (c, 1.0 / 2.4) - 0.055; }

Rgba fromBytes (std::uint32_t rgb)
{
    const auto channel = [rgb] (int shift) { return (float) ((rgb >> shift) & 0xff) / 255.0f; };
    return { channel (16), channel (8), channel (0), 1.0f };
}

Rgba rounded (double r, double g, double b)
{
    const auto channel = [] (double v) { return (float) std::floor (juce::jlimit (0.0, 1.0, v) * 255.0 + 0.5) / 255.0f; };
    return { channel (r), channel (g), channel (b), 1.0f };
}

LinearRgb toLinear (Rgba c)   { return { toLinear (c.r), toLinear (c.g), toLinear (c.b) }; }

/** CIE Lab with the chroma and hue angle: how light, how colourful, which hue. */
struct Lab
{
    double l, a, b, chroma, hue;
};

Lab toLab (Rgba colour)
{
    const auto f = [] (double t) { return t > 216.0 / 24389.0 ? std::cbrt (t) : (24389.0 / 27.0 * t + 16.0) / 116.0; };
    const auto c = toLinear (colour);
    const auto x = f ((0.4124564 * c.r + 0.3575761 * c.g + 0.1804375 * c.b) / 0.95047);
    const auto y = f (0.2126729 * c.r + 0.7151522 * c.g + 0.0721750 * c.b);
    const auto z = f ((0.0193339 * c.r + 0.1191920 * c.g + 0.9503041 * c.b) / 1.08883);

    Lab lab { 116.0 * y - 16.0, 500.0 * (x - y), 200.0 * (y - z), 0.0, 0.0 };
    lab.chroma = std::hypot (lab.a, lab.b);
    lab.hue = std::fmod (juce::radiansToDegrees (std::atan2 (lab.b, lab.a)) + 360.0, 360.0);
    return lab;
}

double hueDifference (double a, double b)
{
    const auto d = std::fmod (std::abs (a - b), 360.0);
    return d > 180.0 ? 360.0 - d : d;
}

/** How different two colours look (CIEDE2000). */
double difference (const Lab& p, const Lab& q)
{
    const auto degrees = [] (double d) { return juce::degreesToRadians (d); };
    const auto chromaWeight = [] (double c) { return std::sqrt (std::pow (c, 7.0) / (std::pow (c, 7.0) + std::pow (25.0, 7.0))); };

    const auto stretch = 1.5 - 0.5 * chromaWeight ((p.chroma + q.chroma) / 2.0);
    const auto a1 = p.a * stretch, a2 = q.a * stretch;
    const auto c1 = std::hypot (a1, p.b), c2 = std::hypot (a2, q.b);
    const auto hueOf = [] (double a, double b)
    {
        return a == 0.0 && b == 0.0 ? 0.0 : std::fmod (juce::radiansToDegrees (std::atan2 (b, a)) + 360.0, 360.0);
    };
    const auto h1 = hueOf (a1, p.b), h2 = hueOf (a2, q.b);

    auto dh = 0.0, hue = h1 + h2;

    if (c1 * c2 != 0.0)
    {
        dh = h2 - h1;
        dh += dh > 180.0 ? -360.0 : dh < -180.0 ? 360.0 : 0.0;
        hue = std::abs (h1 - h2) <= 180.0 ? hue / 2.0 : hue < 360.0 ? (hue + 360.0) / 2.0 : (hue - 360.0) / 2.0;
    }

    const auto dL = q.l - p.l, dC = c2 - c1, dH = 2.0 * std::sqrt (c1 * c2) * std::sin (degrees (dh / 2.0));
    const auto l = (p.l + q.l) / 2.0, c = (c1 + c2) / 2.0;
    const auto t = 1.0 - 0.17 * std::cos (degrees (hue - 30.0)) + 0.24 * std::cos (degrees (2.0 * hue))
                 + 0.32 * std::cos (degrees (3.0 * hue + 6.0)) - 0.2 * std::cos (degrees (4.0 * hue - 63.0));
    const auto lSquared = (l - 50.0) * (l - 50.0);
    const auto sL = 1.0 + 0.015 * lSquared / std::sqrt (20.0 + lSquared), sC = 1.0 + 0.045 * c, sH = 1.0 + 0.015 * c * t;
    const auto blue = (hue - 275.0) / 25.0;
    const auto rotation = -std::sin (degrees (60.0 * std::exp (-blue * blue))) * 2.0 * chromaWeight (c);

    return std::sqrt ((dL / sL) * (dL / sL) + (dC / sC) * (dC / sC) + (dH / sH) * (dH / sH) + rotation * (dC / sC) * (dH / sH));
}

/** "More light on the same pigment": hue and saturation stay put. */
Rgba withGain (Rgba c, double gain)
{
    const auto linear = toLinear (c);
    return rounded (fromLinear (linear.r * gain), fromLinear (linear.g * gain), fromLinear (linear.b * gain));
}

double luminanceOf (double l)   { return l > 8.0 ? std::pow ((l + 16.0) / 116.0, 3.0) : l * 27.0 / 24389.0; }

/** The gain that brings a colour to the lightness `l`. */
double gainTo (double l, Rgba c)   { return luminanceOf (l) / juce::jmax (1.0e-6, luminanceOf (toLab (c).l)); }

/** The colour turned down to the lightness `l`; never up. */
Rgba dimmedTo (double l, Rgba c)   { return withGain (c, juce::jmin (1.0, gainTo (l, c))); }

/** Brightened for use as light: only as far as needed, and half a stop at most. */
Rgba lifted (Rgba c)
{
    constexpr double target = 62.0, halfStop = juce::MathConstants<double>::sqrt2;
    const auto linear = toLinear (c);
    const auto headroom = 1.0 / juce::jmax (1.0e-6, linear.r, linear.g, linear.b);
    const auto gain = juce::jmin (halfStop, headroom, juce::jmax (1.0, gainTo (target, c)));
    return gain <= 1.001 ? c : withGain (c, gain);
}

//==============================================================================
/** A colour as light. */
struct Light
{
    Rgba colour;
    Lab lab;

    explicit Light (Rgba c) : colour (c), lab (toLab (c)) {}

    /** Bright enough for notes on a dark screen. */
    bool glows() const   { return lab.l >= 42.0 && lab.l + 0.15 * lab.chroma >= 55.0 && (lab.chroma >= 12.0 || lab.l >= 70.0); }
};

/** How foreign a drift between two colours gets: the largest hue step (degrees) from a colour on
    the way to the nearer end. The way is Theme's own: round the hue wheel. */
double driftStray (const Light& from, const Light& to)
{
    std::vector<double> ends;

    for (const auto* light : { &from, &to })
        if (light->lab.chroma >= 12.0)
            ends.push_back (light->lab.hue);

    if (ends.empty())
        return 0.0;

    Theme theme;
    theme.palette = { from.colour, to.colour, from.colour, to.colour };
    theme.driftStops = 2;
    double worst = 0.0;

    for (int i = 1; i < 16; ++i)
    {
        // The drift eases between its stops; undo that, so the samples are evenly spaced.
        const auto eased = 0.5 - std::sin (std::asin (1.0 - 2.0 * i / 16.0) / 3.0);
        const auto c = theme.getDriftColourAtStep (eased);
        const auto lab = toLab (rounded (c.r, c.g, c.b));

        if (lab.chroma < 20.0)
            continue;   // greyish: no hue to speak of

        auto nearest = 360.0;

        for (const auto end : ends)
            nearest = juce::jmin (nearest, hueDifference (end, lab.hue));

        worst = juce::jmax (worst, nearest);
    }

    return worst;
}

/** Which colour does what. */
struct Look
{
    Theme::NoteColouring colouring = Theme::NoteColouring::single;
    Rgba low, high;                  // the two note colours (the same one for `single`)
    std::optional<Rgba> lightLine;   // a colour of its own for the light line
    Rgba backgroundTop, backgroundBottom;
};

Look makeLook (const std::vector<Rgba>& combination)
{
    std::vector<Lab> labs;

    for (const auto& c : combination)
        labs.push_back (toLab (c));

    const auto darkest = (size_t) std::distance (labs.begin(), std::min_element (labs.begin(), labs.end(),
                                                                                 [] (const Lab& a, const Lab& b) { return a.l < b.l; }));
    const bool hasOwnDark = labs[darkest].l < 35.0
                            && std::any_of (labs.begin(), labs.end(), [&] (const Lab& c) { return c.l - labs[darkest].l >= 15.0; });

    // Every colour but an own dark one, as light: bright enough for notes, or too dim.
    std::vector<Light> bright, dim;
    auto ground = combination[darkest];

    for (size_t i = 0; i < combination.size(); ++i)
    {
        if (hasOwnDark && i == darkest)
            continue;

        const Light light (lifted (combination[i]));

        if (dim.empty() && ! hasOwnDark && ! light.glows())
            ground = combination[i];

        (light.glows() ? bright : dim).push_back (light);
    }

    const auto lighter = [] (const Light& a, const Light& b) { return a.lab.l < b.lab.l; };

    if (bright.empty())
        bright.push_back (*std::max_element (dim.begin(), dim.end(), lighter));

    Look look;
    look.backgroundTop = dimmedTo (hasOwnDark ? 4.0 : 2.5, ground);
    look.backgroundBottom = dimmedTo (hasOwnDark ? 10.0 : 7.0, ground);

    // Notes: the two that differ most.
    size_t first = 0, second = 0;
    auto most = -1.0;

    for (size_t i = 0; i < bright.size(); ++i)
        for (size_t j = i + 1; j < bright.size(); ++j)
            if (const auto d = difference (bright[i].lab, bright[j].lab); d > most)
            {
                most = d;
                first = i;
                second = j;
            }

    auto low = bright[first], high = bright[second];

    // Light line: the lightest colour the notes don't use.
    std::vector<Light> spare;

    for (size_t i = 0; i < bright.size(); ++i)
        if (i != first && i != second)
            spare.push_back (bright[i]);

    if (spare.empty())
        for (const auto& light : dim)
            if (light.lab.l >= 38.0 && light.lab.chroma >= 10.0)
                spare.push_back (light);

    if (! spare.empty())
        look.lightLine = std::max_element (spare.begin(), spare.end(), lighter)->colour;

    if (first != second)
    {
        const bool greyish = low.lab.chroma < 15.0 || high.lab.chroma < 15.0;
        const auto hueStep = greyish ? 0.0 : hueDifference (low.lab.hue, high.lab.hue);

        // A light and a dark version of one hue: soft and loud. Two hues with only their own
        // neighbours in between: a slow drift. Otherwise never blended: one each side of middle C.
        if (hueStep < 35.0 && std::abs (low.lab.l - high.lab.l) > 14.0)
            look.colouring = Theme::NoteColouring::velocity;
        else if (driftStray (low, high) <= 35.0)
            look.colouring = Theme::NoteColouring::drift;
        else
            look.colouring = Theme::NoteColouring::hands;

        if (look.colouring != Theme::NoteColouring::drift && low.lab.l > high.lab.l)
            std::swap (low, high);   // darker: soft notes / left side
    }

    look.low = low.colour;
    look.high = high.colour;
    return look;
}

//==============================================================================
std::vector<wada::NamedColour> getColours (int number)
{
    std::vector<wada::NamedColour> colours;
    const auto add = [&colours] (const auto& combination)
    {
        for (const auto index : combination)
            colours.push_back (wada::colours[index]);
    };

    if (number < firstTriple)     add (wada::pairs[(size_t) (number - 1)]);
    else if (number < firstQuad)  add (wada::triples[(size_t) (number - firstTriple)]);
    else                          add (wada::quads[(size_t) (number - firstQuad)]);

    return colours;
}

Setup parseSharedLook()
{
    Setup s;
    [[maybe_unused]] const auto result = Setup::fromJson (sharedLook, s);
    jassert (result.wasOk());
    return s;
}

void addAll (std::vector<BuiltInSetup>& setups)
{
    for (int number = 1; number <= WadaSetups::numCombinations; ++number)
        setups.push_back ({ firstOrder + number, WadaSetups::getGroup (number), WadaSetups::make (number) });
}

const BuiltInSetupRegistration registration { addAll };
} // namespace

//==============================================================================
juce::String WadaSetups::getName (int number)
{
    return "Wada " + juce::String (number);
}

bool WadaSetups::isFavourite (int number)
{
    return std::find (favourites.begin(), favourites.end(), number) != favourites.end();
}

SetupGroup WadaSetups::getGroup (int number)
{
    return isFavourite (number)  ? SetupGroup::wadaFavourites
         : number < firstTriple  ? SetupGroup::wadaTwo
         : number < firstQuad    ? SetupGroup::wadaThree
                                 : SetupGroup::wadaFour;
}

Setup WadaSetups::make (int number)
{
    jassert (number >= 1 && number <= numCombinations);
    static const auto shared = parseSharedLook();   // one parse for all combinations

    juce::StringArray names;
    std::vector<Rgba> colours;

    for (const auto& c : getColours (number))
    {
        names.add (c.name);
        colours.push_back (fromBytes (c.rgb));
    }

    const auto look = makeLook (colours);
    auto s = shared;
    s.name = getName (number);
    s.description = names.joinIntoString (", ") + ". Combination " + juce::String (number)
                    + " from Sanzo Wada's dictionary of colour combinations.";

    auto& theme = s.theme;
    theme.name = s.name;
    theme.colouring = look.colouring;

    // Drift loops through the first two; velocity reads all four, from soft to hard.
    theme.palette = look.colouring == Theme::NoteColouring::velocity
                        ? std::array<Rgba, 4> { look.low, look.low, look.high, look.high }
                        : std::array<Rgba, 4> { look.low, look.high, look.low, look.high };
    theme.leftHand = look.low;
    theme.rightHand = look.high;
    theme.sustained = look.low;
    theme.backgroundTop = look.backgroundTop;
    theme.backgroundBottom = look.backgroundBottom;

    auto& keyboard = s.layers.back();
    jassert (keyboard.type == "keyboard");

    // "theme" gives the line each key's own note colour, "drift" the one colour of the moment.
    if (look.lightLine.has_value())
    {
        keyboard.params.set ("rimColour", "custom");
        keyboard.params.set ("rimCustomColour", json::fromColour (*look.lightLine));
    }
    else
        keyboard.params.set ("rimColour", look.colouring == Theme::NoteColouring::hands ? "theme" : "drift");

    return s;
}
} // namespace glitter::render
