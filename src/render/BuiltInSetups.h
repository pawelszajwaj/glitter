#pragma once

#include "Setup.h"

#include <vector>

namespace glitter::render
{
/** The groups setups are listed and stepped through in (V-020, V-023). */
enum class SetupGroup
{
    featured,         // built-ins with order BuiltInSetups::firstFeaturedOrder and up
    basic,            // the older built-ins
    user,             // the user's own files
    wadaFavourites,   // Sanzo Wada's colour combinations (V-023, WadaSetups.h): the user's favourites,
    wadaTwo,          // then the others by their number of colours
    wadaThree,
    wadaFour
};

/** One compiled-in setup with its place. */
struct BuiltInSetup
{
    int order;
    SetupGroup group;
    Setup setup;
};

/** The setups compiled into Glitter (V-001). Each family registers its own from its own
    .cpp, with one static line, so parallel workers never edit a shared list:

        static const BuiltInSetupRegistration neon { 110, [] { Setup s; s.name = "Neon"; ...; return s; } };

    `order` sorts the cycle (F6): 0–99 core (Midnight is 0, the default), 100s colour,
    200s elements, 300s weather, 400s special, 500 and up calm and palettes. Equal orders sort
    by name. The order also decides the group (V-020): firstFeaturedOrder and up is Featured.
    A large family made by a rule registers one function that adds all its setups, and gives
    each one's group itself, whatever its order (V-023: WadaSetups.cpp, orders 601 - 948).
    Registration happens at static-initialisation time; afterwards read-only.
*/
class BuiltInSetups
{
public:
    using Factory = Setup (*)();
    using FamilyFactory = void (*) (std::vector<BuiltInSetup>&);   // adds its setups. V-023

    /** Setups with this order or a higher one are in the Featured group (SetupLibrary). V-020 */
    static constexpr int firstFeaturedOrder = 500;

    static void add (int order, Factory factory);
    static void addFamily (FamilyFactory factory);   // V-023

    /** Every built-in setup, built fresh, in cycle order. */
    static std::vector<Setup> getAll();

    /** The same, with each one's order number and group. V-023 */
    static std::vector<BuiltInSetup> getAllWithGroups();

    /** The default setup: Midnight, the original Glitter look. */
    static Setup getDefault();
};

struct BuiltInSetupRegistration
{
    BuiltInSetupRegistration (int order, BuiltInSetups::Factory factory) { BuiltInSetups::add (order, factory); }
    explicit BuiltInSetupRegistration (BuiltInSetups::FamilyFactory factory) { BuiltInSetups::addFamily (factory); }
};
} // namespace glitter::render
