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

    TEST(MWGuiBarterQuantityTest, aShortSlideShouldChangeNothing)
    {
        EXPECT_EQ(afterSlide(2, 20, 0.f), 2);
        EXPECT_EQ(afterSlide(2, 20, 4.f), 2);
        EXPECT_EQ(afterSlide(2, 20, -4.f), 2);
    }

    TEST(MWGuiBarterQuantityTest, theFirstItemsShouldTakeFiveMillimetresEach)
    {
        EXPECT_EQ(afterSlide(0, 20, 5.f), 1);
        EXPECT_EQ(afterSlide(0, 20, 14.f), 2);
        EXPECT_EQ(afterSlide(0, 20, 20.f), 4);
    }

    TEST(MWGuiBarterQuantityTest, slidingLeftShouldTakeItemsOut)
    {
        EXPECT_EQ(afterSlide(4, 20, -10.f), 2);
        EXPECT_EQ(afterSlide(4, 20, -30.f), 0);
    }

    TEST(MWGuiBarterQuantityTest, theRestOfABigStackShouldGoByInTwentyFiveMillimetres)
    {
        EXPECT_EQ(afterSlide(0, 105, 25.f), 5);
        EXPECT_EQ(afterSlide(0, 105, 37.5f), 55);
        EXPECT_EQ(afterSlide(0, 105, 50.f), 105);
        EXPECT_EQ(afterSlide(105, 105, -50.f), 0);
    }

    TEST(MWGuiBarterQuantityTest, aSmallStackShouldKeepFiveMillimetresAnItem)
    {
        EXPECT_EQ(afterSlide(0, 8, 30.f), 6);
        EXPECT_EQ(afterSlide(0, 8, 35.f), 7);
    }

    TEST(MWGuiBarterQuantityTest, aSlideShouldStopAtTheWholeStackAndAtNone)
    {
        EXPECT_EQ(afterSlide(1, 3, 100.f), 3);
        EXPECT_EQ(afterSlide(1, 3, -100.f), 0);
        EXPECT_EQ(afterSlide(0, 1, 5.f), 1);
    }
}
