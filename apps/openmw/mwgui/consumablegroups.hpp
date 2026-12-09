#ifndef OPENMW_MWGUI_CONSUMABLEGROUPS_H
#define OPENMW_MWGUI_CONSUMABLEGROUPS_H

#include <string>

namespace MWGui
{
    /// A group in the inventory's Consumables tab. Potions and magic scrolls are grouped by their main effect, so all
    /// the Restore Health potions sit together. Ingredients have a group of their own.
    struct ConsumableGroup
    {
        bool mIngredients = false;
        std::string mEffect;

        bool operator==(const ConsumableGroup&) const = default;
    };

    /// The order of the Consumables tab's groups: the effects in the order of their names, then the ingredients last.
    /// An ingredient has up to four effects, and the player may not know them yet, so grouping ingredients by their
    /// first effect would mislead. Players carry many of them, so they come after the potions and scrolls that a
    /// player looks for in a fight.
    inline bool consumableGroupBefore(const ConsumableGroup& a, const ConsumableGroup& b)
    {
        if (a.mIngredients != b.mIngredients)
            return b.mIngredients;
        return a.mEffect < b.mEffect;
    }
}

#endif
