#include "apps/openmw/mwgui/menutabs.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui;

    TEST(MWGuiMenuTabsTest, everyTabShouldShowWhenNothingIsHidden)
    {
        const MenuTabs tabs = shownMenuTabs(GW_ALL, GW_None, true);
        EXPECT_TRUE(tabs.mMap);
        EXPECT_TRUE(tabs.mInventory);
        EXPECT_TRUE(tabs.mMagic);
        EXPECT_TRUE(tabs.mStats);
        EXPECT_TRUE(tabs.mJournal);
    }

    TEST(MWGuiMenuTabsTest, aModAskingForNoWindowsShouldGetNoTabs)
    {
        const MenuTabs tabs = shownMenuTabs(GW_ALL, GW_Map | GW_Inventory | GW_Magic | GW_Stats, true);
        EXPECT_FALSE(tabs.mMap);
        EXPECT_FALSE(tabs.mInventory);
        EXPECT_FALSE(tabs.mMagic);
        EXPECT_FALSE(tabs.mStats);
        EXPECT_FALSE(tabs.mJournal);
    }

    TEST(MWGuiMenuTabsTest, aModAskingForOneWindowShouldKeepTheJournalWithIt)
    {
        const MenuTabs tabs = shownMenuTabs(GW_ALL, GW_Inventory | GW_Magic | GW_Stats, true);
        EXPECT_TRUE(tabs.mMap);
        EXPECT_FALSE(tabs.mInventory);
        EXPECT_FALSE(tabs.mMagic);
        EXPECT_FALSE(tabs.mStats);
        EXPECT_TRUE(tabs.mJournal);
    }

    TEST(MWGuiMenuTabsTest, aWindowTheGameHidesShouldStayHidden)
    {
        const MenuTabs tabs = shownMenuTabs(GW_Map | GW_Inventory, GW_None, true);
        EXPECT_TRUE(tabs.mMap);
        EXPECT_TRUE(tabs.mInventory);
        EXPECT_FALSE(tabs.mMagic);
        EXPECT_FALSE(tabs.mStats);
    }

    TEST(MWGuiMenuTabsTest, theJournalShouldHideWhenTheGameDoesNotAllowIt)
    {
        EXPECT_FALSE(shownMenuTabs(GW_ALL, GW_None, false).mJournal);
    }
}
