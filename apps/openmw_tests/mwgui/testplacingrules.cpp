#include "apps/openmw/mwgui/placingrules.hpp"

#include <cmath>

#include <osg/Math>

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui::Placing;

    TEST(MWGuiPlacingRulesTest, aFloorAndAGentleSlopeShouldTakeAnItem)
    {
        EXPECT_TRUE(isFlatEnough(osg::Vec3f(0, 0, 1)));
        EXPECT_TRUE(isFlatEnough(osg::Vec3f(0, 0, 5)));
        const float slope = osg::DegreesToRadians(25.f);
        EXPECT_TRUE(isFlatEnough(osg::Vec3f(std::sin(slope), 0, std::cos(slope))));
    }

    TEST(MWGuiPlacingRulesTest, aWallASteepSlopeAndACeilingShouldNot)
    {
        EXPECT_FALSE(isFlatEnough(osg::Vec3f(1, 0, 0)));
        const float slope = osg::DegreesToRadians(35.f);
        EXPECT_FALSE(isFlatEnough(osg::Vec3f(0, std::sin(slope), std::cos(slope))));
        EXPECT_FALSE(isFlatEnough(osg::Vec3f(0, 0, -1)));
        EXPECT_FALSE(isFlatEnough(osg::Vec3f()));
    }

    TEST(MWGuiPlacingRulesTest, theReachShouldCountFromThePlayer)
    {
        EXPECT_TRUE(isInReach(200.f, 0.f));
        EXPECT_FALSE(isInReach(201.f, 0.f));
        // In third person, the camera is further back.
        EXPECT_TRUE(isInReach(340.f, 150.f));
        EXPECT_FALSE(isInReach(360.f, 150.f));
        EXPECT_FALSE(isInReach(201.f, -50.f));
    }

    TEST(MWGuiPlacingRulesTest, eachStepShouldTurnTheItemByAnEighth)
    {
        EXPECT_NEAR(turned(0.f, 1), osg::PI_4f, 1e-5f);
        EXPECT_NEAR(turned(0.f, -2), -osg::PI_2f, 1e-5f);
        EXPECT_NEAR(turned(osg::PIf - 0.1f, 1), -osg::PIf + osg::PI_4f - 0.1f, 1e-5f);
    }

    TEST(MWGuiPlacingRulesTest, anItemShouldRestOnTheSpotWithItsMiddleOverIt)
    {
        const osg::BoundingBox bounds(osg::Vec3f(-10, 0, -4), osg::Vec3f(30, 20, 16));
        EXPECT_EQ(restingOffset(bounds), osg::Vec3f(-10, -10, 4));
        EXPECT_EQ(restingOffset(osg::BoundingBox()), osg::Vec3f());
    }

    TEST(MWGuiPlacingRulesTest, theStickShouldTurnAsTheCameraStickDoes)
    {
        const osg::Vec2f turn = stickTurn(1.f, -0.5f, 0.1f, 1.f, 1.f, false, false);
        EXPECT_NEAR(turn.x(), 100.f / 256.f, 1e-5f);
        EXPECT_NEAR(turn.y(), -50.f / 256.f, 1e-5f);
        const osg::Vec2f inverted = stickTurn(1.f, -0.5f, 0.1f, 1.f, 2.f, true, true);
        EXPECT_NEAR(inverted.x(), -100.f / 256.f, 1e-5f);
        EXPECT_NEAR(inverted.y(), 100.f / 256.f, 1e-5f);
    }

    TEST(MWGuiPlacingRulesTest, aStickNearTheMiddleShouldNotTurn)
    {
        EXPECT_EQ(stickTurn(0.1f, -0.1f, 0.1f, 1.f, 1.f, false, false), osg::Vec2f());
    }
}
