#include "apps/openmw/mwgui/journallayout.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui::JournalLayout;

    TEST(MWGuiJournalLayoutTest, aWideRowShouldKeepTheColumnsAtTheirFullWidths)
    {
        const Columns wide = columns(732);
        EXPECT_EQ(wide.mPlace, 170);
        EXPECT_EQ(wide.mFaction, 180);
        EXPECT_EQ(wide.mName, 732 - 8 - 170 - 180 - 12 - 16);
    }

    TEST(MWGuiJournalLayoutTest, aNarrowRowShouldShrinkTheColumnsToGiveTheNameMoreRoom)
    {
        const Columns narrow = columns(568);
        EXPECT_EQ(narrow.mPlace, 136);
        EXPECT_EQ(narrow.mFaction, 142);
        EXPECT_EQ(narrow.mName, 568 - 8 - 136 - 142 - 12 - 16);
        EXPECT_GT(narrow.mName, 568 - 8 - 170 - 180 - 12 - 16);
    }

    TEST(MWGuiJournalLayoutTest, aRowTooNarrowForAnyNameShouldLeaveNoRoomRatherThanLess)
    {
        EXPECT_EQ(columns(20).mName, 0);
    }
}
