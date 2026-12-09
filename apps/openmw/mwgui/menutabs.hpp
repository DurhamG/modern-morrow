#ifndef OPENMW_MWGUI_MENUTABS_H
#define OPENMW_MWGUI_MENUTABS_H

#include "mode.hpp"

namespace MWGui
{
    /// Which tabs of the controller menus show in the Interface mode.
    struct MenuTabs
    {
        bool mMap = false;
        bool mInventory = false;
        bool mMagic = false;
        bool mStats = false;
        bool mJournal = false;
    };

    /// `shown` holds the Interface mode's windows that the player and the game let show, as GuiWindow flags.
    /// `hiddenByLua` holds the ones a Lua script has hidden, such as a mod that asks for the mode with none of its
    /// windows, to show the mouse pointer over a menu of its own. The journal isn't one of the mode's windows, so it
    /// shows when the game allows it. But it hides when no other tab shows, so that no tab covers the mod's menu.
    inline MenuTabs shownMenuTabs(int shown, int hiddenByLua, bool journalAllowed)
    {
        const int visible = shown & ~hiddenByLua;
        MenuTabs tabs;
        tabs.mMap = (visible & GW_Map) != 0;
        tabs.mInventory = (visible & GW_Inventory) != 0;
        tabs.mMagic = (visible & GW_Magic) != 0;
        tabs.mStats = (visible & GW_Stats) != 0;
        tabs.mJournal = journalAllowed && (tabs.mMap || tabs.mInventory || tabs.mMagic || tabs.mStats);
        return tabs;
    }
}

#endif
