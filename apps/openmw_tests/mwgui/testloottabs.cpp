#include "apps/openmw/mwgui/loottabs.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui;

    // All, Equipment, Consumables, Notes, Tools and Misc, with items on Equipment and Tools.
    const std::vector<bool> sSomeTabs = { true, true, false, false, true, false };

    TEST(MWGuiLootTabsTest, allShouldShowEveryItem)
    {
        for (int itemTab = 1; itemTab < 6; ++itemTab)
            EXPECT_TRUE(isInLootTab(sLootTabAll, itemTab));
    }

    TEST(MWGuiLootTabsTest, aCategoryShouldShowOnlyItsOwnItems)
    {
        EXPECT_TRUE(isInLootTab(2, 2));
        EXPECT_FALSE(isInLootTab(2, 1));
    }

    TEST(MWGuiLootTabsTest, theShoulderButtonsShouldSkipTabsWithNoItems)
    {
        EXPECT_EQ(steppedLootTab(1, 1, sSomeTabs), 4);
        EXPECT_EQ(steppedLootTab(4, -1, sSomeTabs), 1);
    }

    TEST(MWGuiLootTabsTest, theShoulderButtonsShouldWrapAroundThroughAll)
    {
        EXPECT_EQ(steppedLootTab(4, 1, sSomeTabs), sLootTabAll);
        EXPECT_EQ(steppedLootTab(sLootTabAll, -1, sSomeTabs), 4);
    }

    TEST(MWGuiLootTabsTest, anEmptyContainerShouldStayOnAll)
    {
        const std::vector<bool> empty = { true, false, false, false, false, false };
        EXPECT_EQ(steppedLootTab(sLootTabAll, 1, empty), sLootTabAll);
        EXPECT_EQ(steppedLootTab(sLootTabAll, -1, empty), sLootTabAll);
    }

    TEST(MWGuiLootTabsTest, aTabThatStillHasItemsShouldStay)
    {
        EXPECT_EQ(shownLootTab(4, sSomeTabs), 4);
    }

    TEST(MWGuiLootTabsTest, aTabWhoseItemsAreAllTakenShouldGoBackToAll)
    {
        EXPECT_EQ(shownLootTab(2, sSomeTabs), sLootTabAll);
    }
}
