#include "SetupMenu.h"

namespace glitter
{
namespace
{
using Group = render::SetupGroup;
using Library = render::SetupLibrary;

bool isWada (Group group)
{
    return group == Group::wadaFavourites || group == Group::wadaTwo || group == Group::wadaThree || group == Group::wadaFour;
}

bool tickItems (juce::PopupMenu& menu, int itemId)
{
    bool found = false;

    for (juce::PopupMenu::MenuItemIterator i (menu); i.next();)
    {
        auto& item = i.getItem();
        item.isTicked = item.subMenu != nullptr ? tickItems (*item.subMenu, itemId)
                                                : item.itemID != 0 && item.itemID == itemId;
        found = found || item.isTicked;
    }

    return found;
}
} // namespace

void SetupMenu::addSetups (juce::PopupMenu& menu, const Library& library,
                           const std::function<void (const juce::String& name)>& onPick)
{
    const auto& setups = library.getSetups();
    const auto nameOf = [&setups] (int index) { return setups[(size_t) index].name; };

    const auto addRange = [&] (juce::PopupMenu& target, const std::vector<int>& members, size_t begin, size_t end)
    {
        for (auto i = begin; i < end; ++i)
        {
            juce::PopupMenu::Item item (nameOf (members[i]));
            item.itemID = members[i] + 1;

            if (onPick)
                item.action = [onPick, name = item.text] { onPick (name); };

            target.addItem (std::move (item));
        }
    };

    bool inWada = false;

    for (const auto group : Library::allGroups)
    {
        const auto members = library.getGroupMembers (group);

        if (members.empty())
            continue;

        if (! isWada (group))
        {
            inWada = false;
            menu.addSectionHeader (Library::getGroupName (group));
            addRange (menu, members, 0, members.size());
            continue;
        }

        if (! std::exchange (inWada, true))
            menu.addSectionHeader ("Sanzo Wada");

        juce::PopupMenu groupMenu;

        if (members.size() <= (size_t) blockSize)
            addRange (groupMenu, members, 0, members.size());
        else
            for (size_t begin = 0; begin < members.size(); begin += (size_t) blockSize)
            {
                const auto end = juce::jmin (members.size(), begin + (size_t) blockSize);
                juce::PopupMenu block;
                addRange (block, members, begin, end);
                groupMenu.addSubMenu (nameOf (members[begin]) + " - " + nameOf (members[end - 1]), std::move (block));
            }

        menu.addSubMenu (Library::getGroupName (group), std::move (groupMenu));
    }
}

void SetupMenu::tick (juce::PopupMenu& menu, int itemId)
{
    tickItems (menu, itemId);
}
} // namespace glitter
