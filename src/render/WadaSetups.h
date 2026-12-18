#pragma once

#include "BuiltInSetups.h"

namespace glitter::render
{
/** V-023: Sanzo Wada's 348 colour combinations as built-in setups, in Night Prelude's quiet
    style (glass notes, dust, a light line along the keys).

    Nothing is written out per combination: WadaColours.h has the colours and the lists, and
    WadaSetups.cpp gives each colour its job (notes, light line, background) by rule. The
    user's favourites are the list at the top of WadaSetups.cpp. Logic only.
*/
struct WadaSetups
{
    static constexpr int numCombinations = 348;

    /** "Wada 139" for combination 139. */
    static juce::String getName (int number);

    static bool isFavourite (int number);

    /** Favourites, or the group for the combination's number of colours: every combination
        is in exactly one. */
    static SetupGroup getGroup (int number);

    /** The setup for a combination, by its number in the book (1 - 348). */
    static Setup make (int number);
};
} // namespace glitter::render
