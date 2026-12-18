#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "render/SetupLibrary.h"

namespace glitter
{
/** V-023: the library's setups as menu items, the same way in the right-click menu and the
    drop-down lists: a heading per group, and the Wada groups as submenus (the large ones split
    into blocks), so that 348 combinations don't make an endless list. */
struct SetupMenu
{
    /** Setups in one submenu; a larger group is split. */
    static constexpr int blockSize = 30;

    /** Adds every setup. An item's id is the setup's library index + 1. `onPick`, if given, is
        called with the name of the item that was clicked. */
    static void addSetups (juce::PopupMenu& menu, const render::SetupLibrary& library,
                           const std::function<void (const juce::String& name)>& onPick = {});

    /** Ticks the item with this id and the submenus it is in, and nothing else. */
    static void tick (juce::PopupMenu& menu, int itemId);
};
} // namespace glitter
