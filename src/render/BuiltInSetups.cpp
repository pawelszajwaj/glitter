#include "BuiltInSetups.h"

#include <algorithm>

namespace glitter::render
{
namespace
{
struct Entry
{
    int order;
    BuiltInSetups::Factory factory;
};

std::vector<Entry>& getEntries()
{
    static std::vector<Entry> entries;   // built on first use: safe from other static initialisers
    return entries;
}

std::vector<BuiltInSetups::FamilyFactory>& getFamilies()
{
    static std::vector<BuiltInSetups::FamilyFactory> families;   // as above
    return families;
}

//==============================================================================
// Core setups. Other families live in their own files (see BuiltInSetups.h).

/** The original Glitter look: Midnight theme, every layer at its defaults. */
Setup midnight()
{
    Setup s;
    s.name = "Midnight";
    s.description = "Ice-blue trails and sparks on deep navy. The original look.";
    return s;
}

/** Same layers, tuned differently: slow-rising thin ribbons with wide halos, a sky that
    glows from the top, and sparks that float up instead of falling. */
Setup aurora()
{
    Setup s;
    s.name = "Aurora";
    s.description = "Thin glowing ribbons, floating sparks, a sky lit from above.";
    s.theme = Theme::aurora();
    s.noteSpeed = 120.0f;
    s.particleAmount = 1.3f;
    s.bloomAmount = 1.4f;

    s.layers[0].params.set ("style", "inverted");
    s.layers[0].params.set ("brightness", 2.2);

    s.layers[1].params.set ("width", 0.45);
    s.layers[1].params.set ("halo", 2.0);
    s.layers[1].params.set ("brightness", 1.15);
    s.layers[1].params.set ("fadeZone", 0.8);

    s.layers[2].params.set ("bursts", 0.5);
    s.layers[2].params.set ("embers", 3.0);
    s.layers[2].params.set ("gravity", -0.4);
    s.layers[2].params.set ("spread", 1.8);
    s.layers[2].params.set ("speed", 0.6);
    s.layers[2].params.set ("flare", false);
    return s;
}

const BuiltInSetupRegistration midnightRegistration { 0, midnight };
const BuiltInSetupRegistration auroraRegistration { 1, aurora };
} // namespace

void BuiltInSetups::add (int order, Factory factory)
{
    jassert (factory != nullptr);

    if (factory != nullptr)
        getEntries().push_back ({ order, factory });
}

void BuiltInSetups::addFamily (FamilyFactory factory)
{
    jassert (factory != nullptr);

    if (factory != nullptr)
        getFamilies().push_back (factory);
}

std::vector<BuiltInSetup> BuiltInSetups::getAllWithGroups()
{
    std::vector<BuiltInSetup> setups;

    for (const auto& e : getEntries())
        setups.push_back ({ e.order, e.order >= firstFeaturedOrder ? SetupGroup::featured : SetupGroup::basic, e.factory() });

    for (const auto family : getFamilies())
        family (setups);

    std::stable_sort (setups.begin(), setups.end(), [] (const BuiltInSetup& a, const BuiltInSetup& b)
    {
        if (a.order != b.order)
            return a.order < b.order;

        return a.setup.name.compareNatural (b.setup.name) < 0;
    });

    return setups;
}

std::vector<Setup> BuiltInSetups::getAll()
{
    std::vector<Setup> setups;

    for (auto& s : getAllWithGroups())
        setups.push_back (std::move (s.setup));

    return setups;
}

Setup BuiltInSetups::getDefault()
{
    return midnight();
}
} // namespace glitter::render
