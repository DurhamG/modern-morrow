#include "apps/openmw/mwinput/menupointer.hpp"

#include <gtest/gtest.h>

namespace MWInput
{
    namespace
    {
        TEST(MWInputMenuPointerTest, pointerShouldHideUntilTheMouseIsUsed)
        {
            EXPECT_FALSE(menuPointerShown(std::nullopt));
        }

        TEST(MWInputMenuPointerTest, pointerShouldShowRightAfterTheMouseIsUsed)
        {
            EXPECT_TRUE(menuPointerShown(0.f));
        }

        TEST(MWInputMenuPointerTest, pointerShouldShowForThreeSeconds)
        {
            EXPECT_TRUE(menuPointerShown(2.9f));
            EXPECT_FALSE(menuPointerShown(3.f));
            EXPECT_FALSE(menuPointerShown(60.f));
        }
    }
}
