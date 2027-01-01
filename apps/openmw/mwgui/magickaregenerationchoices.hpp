#ifndef OPENMW_MWGUI_MAGICKAREGENERATIONCHOICES_H
#define OPENMW_MWGUI_MAGICKAREGENERATIONCHOICES_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <string>

namespace MWGui
{
    /// The choices the menus offer for the Magicka Regeneration setting, in their order: off, then how many seconds an
    /// empty pool takes to fill.
    inline constexpr std::array<int, 11> sMagickaRegenerationChoices
        = { 0, 30, 60, 90, 120, 150, 180, 210, 240, 270, 300 };

    /// The choice nearest to a value, such as one set by hand in settings.cfg. Only 0 is off, so a very short time
    /// shows as the shortest one.
    inline std::size_t nearestMagickaRegenerationChoice(int value)
    {
        if (value <= 0)
            return 0;
        std::size_t nearest = 1;
        for (std::size_t i = 2; i < sMagickaRegenerationChoices.size(); ++i)
            if (std::abs(sMagickaRegenerationChoices[i] - value)
                < std::abs(sMagickaRegenerationChoices[nearest] - value))
                nearest = i;
        return nearest;
    }

    /// The choice that steps from the one nearest a value, delta places along the list. Past either end, it wraps
    /// round when wrap is true, and stops at the end otherwise.
    inline int stepMagickaRegenerationChoice(int value, int delta, bool wrap)
    {
        const int count = static_cast<int>(sMagickaRegenerationChoices.size());
        int index = static_cast<int>(nearestMagickaRegenerationChoice(value)) + delta;
        if (wrap)
            index = ((index % count) + count) % count;
        else
            index = std::clamp(index, 0, count - 1);
        return sMagickaRegenerationChoices[static_cast<std::size_t>(index)];
    }

    /// How the menus show a choice, such as "Off" or "60 seconds", in the player's language.
    std::string magickaRegenerationText(int seconds);
}

#endif
