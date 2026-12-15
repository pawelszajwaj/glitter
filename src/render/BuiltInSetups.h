#pragma once

#include "Setup.h"

#include <vector>

namespace glitter::render
{
/** The setups compiled into Glitter (V-001). Each family registers its own from its own
    .cpp, with one static line, so parallel workers never edit a shared list:

        static const BuiltInSetupRegistration neon { 110, [] { Setup s; s.name = "Neon"; ...; return s; } };

    `order` sorts the cycle (F6): 0–99 core (Midnight is 0, the default), 100s colour,
    200s elements, 300s weather, 400s special. Equal orders sort by name.
    Registration happens at static-initialisation time; afterwards read-only.
*/
class BuiltInSetups
{
public:
    using Factory = Setup (*)();

    static void add (int order, Factory factory);

    /** Every built-in setup, built fresh, in cycle order. */
    static std::vector<Setup> getAll();

    /** The default setup: Midnight, the original Glitter look. */
    static Setup getDefault();
};

struct BuiltInSetupRegistration
{
    BuiltInSetupRegistration (int order, BuiltInSetups::Factory factory) { BuiltInSetups::add (order, factory); }
};
} // namespace glitter::render
