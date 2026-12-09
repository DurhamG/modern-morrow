#include "apps/openmw/mwgui/map3dfloors.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui;

    TEST(MWGuiMap3DFloorsTest, aPlayerOnTheMiddleFloorShouldSeeOneFloorDownAndUp)
    {
        // Three storeys, with the player on the middle one.
        const Map3DFloorSteps steps = map3DFloorSteps(256.f, 0.f, 768.f);
        EXPECT_EQ(steps.mLowest, -1);
        EXPECT_EQ(steps.mHighest, 2);
    }

    TEST(MWGuiMap3DFloorsTest, theLastStepUpShouldCutAboveEverything)
    {
        const Map3DFloorSteps steps = map3DFloorSteps(0.f, 0.f, 600.f);
        EXPECT_GE(steps.mHighest * sMap3DFloorHeight + sMap3DHeadroom, 600.f);
        EXPECT_LT((steps.mHighest - 1) * sMap3DFloorHeight + sMap3DHeadroom, 600.f);
    }

    TEST(MWGuiMap3DFloorsTest, theLowestStepShouldNotLookBelowTheBottom)
    {
        const Map3DFloorSteps steps = map3DFloorSteps(600.f, 0.f, 800.f);
        EXPECT_GE(600.f + steps.mLowest * sMap3DFloorHeight, 0.f);
        EXPECT_LT(600.f + (steps.mLowest - 1) * sMap3DFloorHeight, 0.f);
    }

    TEST(MWGuiMap3DFloorsTest, aOneStoreyRoomShouldHaveNoStepsDown)
    {
        const Map3DFloorSteps steps = map3DFloorSteps(0.f, -10.f, 150.f);
        EXPECT_EQ(steps.mLowest, 0);
        EXPECT_EQ(steps.mHighest, 0);
    }

    TEST(MWGuiMap3DFloorsTest, thePlayersOwnFloorShouldAlwaysBeAllowed)
    {
        // The player stands outside the interior's objects, such as on a ledge that the bounds leave out.
        const Map3DFloorSteps above = map3DFloorSteps(5000.f, 0.f, 800.f);
        EXPECT_EQ(above.mHighest, 0);
        const Map3DFloorSteps below = map3DFloorSteps(-5000.f, 0.f, 800.f);
        EXPECT_EQ(below.mLowest, 0);
    }
}
