#include "apps/openmw/mwgui/barterquantity.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui::BarterQuantity;

    TEST(MWGuiBarterQuantityTest, aPressShouldPutOneMoreOfAStackIntoTheDeal)
    {
        EXPECT_EQ(afterPress(0, 20), 1);
        EXPECT_EQ(afterPress(1, 20), 2);
        EXPECT_EQ(afterPress(19, 20), 20);
    }

    TEST(MWGuiBarterQuantityTest, aPressShouldTakeAWholeStackBackOut)
    {
        EXPECT_EQ(afterPress(20, 20), 0);
    }

    TEST(MWGuiBarterQuantityTest, aPressShouldPutASingleItemInAndTakeItOut)
    {
        EXPECT_EQ(afterPress(0, 1), 1);
        EXPECT_EQ(afterPress(1, 1), 0);
    }
}
