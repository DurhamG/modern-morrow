#include "apps/openmw/mwmechanics/makeway.hpp"

#include <gtest/gtest.h>

#include <cmath>

namespace MWMechanics::MakeWay
{
    namespace
    {
        // Morrowind's actors have a collision radius of about 29 units.
        constexpr float sRadius = 29.f;

        TEST(MWMechanicsMakeWayTest, walkingStraightIntoSomeoneShouldCount)
        {
            EXPECT_TRUE(isWalkingInto({ 0, 0 }, { 0, 1 }, sRadius, { 0, 60 }, sRadius));
        }

        TEST(MWMechanicsMakeWayTest, theHeadingShouldNotNeedToBeOfLengthOne)
        {
            EXPECT_TRUE(isWalkingInto({ 0, 0 }, { 0, 0.3f }, sRadius, { 0, 60 }, sRadius));
        }

        TEST(MWMechanicsMakeWayTest, someoneOutOfReachShouldNotCount)
        {
            EXPECT_FALSE(isWalkingInto({ 0, 0 }, { 0, 1 }, sRadius, { 0, 80 }, sRadius));
        }

        TEST(MWMechanicsMakeWayTest, brushingPastSomeoneShouldNotCount)
        {
            // Touching, but the player is walking past them, more than 60 degrees away.
            EXPECT_FALSE(isWalkingInto({ 0, 0 }, { 0, 1 }, sRadius, { 55, 20 }, sRadius));
            // Touching, and within 60 degrees.
            EXPECT_TRUE(isWalkingInto({ 0, 0 }, { 0, 1 }, sRadius, { 30, 52 }, sRadius));
        }

        TEST(MWMechanicsMakeWayTest, standingStillOrWalkingAwayShouldNotCount)
        {
            EXPECT_FALSE(isWalkingInto({ 0, 0 }, { 0, 0 }, sRadius, { 0, 60 }, sRadius));
            EXPECT_FALSE(isWalkingInto({ 0, 0 }, { 0, -1 }, sRadius, { 0, 60 }, sRadius));
        }

        TEST(MWMechanicsMakeWayTest, thePlayersSideShouldBePassedThrough)
        {
            Actor follower;
            follower.mSidesWithPlayer = true;
            follower.mStandsOrWanders = true;
            follower.mCanWalk = true;
            EXPECT_EQ(respond(follower), Response::PassThrough);
            follower.mFighting = true;
            EXPECT_EQ(respond(follower), Response::PassThrough);
        }

        TEST(MWMechanicsMakeWayTest, someoneFightingShouldStay)
        {
            Actor guard;
            guard.mFighting = true;
            guard.mStandsOrWanders = true;
            guard.mCanWalk = true;
            EXPECT_EQ(respond(guard), Response::Stay);
        }

        TEST(MWMechanicsMakeWayTest, someoneStandingOrWanderingShouldStepAside)
        {
            Actor townsperson;
            townsperson.mStandsOrWanders = true;
            townsperson.mCanWalk = true;
            EXPECT_EQ(respond(townsperson), Response::StepAside);
        }

        TEST(MWMechanicsMakeWayTest, someoneWhoCannotStepAsideShouldBePassedThrough)
        {
            Actor paralysed;
            paralysed.mStandsOrWanders = true;
            EXPECT_EQ(respond(paralysed), Response::PassThrough);

            Actor travelling;
            travelling.mCanWalk = true;
            EXPECT_EQ(respond(travelling), Response::PassThrough);
        }

        TEST(MWMechanicsMakeWayTest, theSideSomeoneIsOnShouldComeFirst)
        {
            // Walking north, with the actor a little to the left, the left spot comes first.
            const std::array<osg::Vec2f, 2> left = sideSpots({ 0, 0 }, { 0, 1 }, sRadius, { -5, 60 }, sRadius);
            EXPECT_LT(left[0].x(), 0.f);
            EXPECT_GT(left[1].x(), 0.f);
            const std::array<osg::Vec2f, 2> right = sideSpots({ 0, 0 }, { 0, 1 }, sRadius, { 5, 60 }, sRadius);
            EXPECT_GT(right[0].x(), 0.f);
            EXPECT_LT(right[1].x(), 0.f);
        }

        TEST(MWMechanicsMakeWayTest, aSideSpotShouldLeaveRoomToPass)
        {
            // Both radii, a gap of 16, and 1.2 radii for stopping short, beside where the actor is, as far ahead as
            // they are.
            const std::array<osg::Vec2f, 2> spots = sideSpots({ 0, 0 }, { 0, 2 }, sRadius, { 0, 60 }, sRadius);
            EXPECT_FLOAT_EQ(std::abs(spots[0].x()), 108.8f);
            EXPECT_FLOAT_EQ(std::abs(spots[1].x()), 108.8f);
            EXPECT_FLOAT_EQ(spots[0].y(), 60.f);
            EXPECT_FLOAT_EQ(spots[1].y(), 60.f);
        }

        TEST(MWMechanicsMakeWayTest, sideSpotsShouldFollowTheHeading)
        {
            // Walking east, the spots are north and south of the actor.
            const std::array<osg::Vec2f, 2> spots = sideSpots({ 0, 0 }, { 1, 0 }, sRadius, { 60, 10 }, sRadius);
            EXPECT_FLOAT_EQ(spots[0].x(), 60.f);
            EXPECT_FLOAT_EQ(spots[0].y(), 108.8f);
            EXPECT_FLOAT_EQ(spots[1].x(), 60.f);
            EXPECT_FLOAT_EQ(spots[1].y(), -108.8f);
        }

        TEST(MWMechanicsMakeWayTest, actorsShouldBeApartOnlyWithRoomBetween)
        {
            EXPECT_FALSE(areApart({ 0, 0 }, sRadius, { 0, 30 }, sRadius));
            EXPECT_FALSE(areApart({ 0, 0 }, sRadius, { 0, 74 }, sRadius));
            EXPECT_TRUE(areApart({ 0, 0 }, sRadius, { 0, 75 }, sRadius));
        }

        TEST(MWMechanicsMakeWayTest, someoneShouldWalkBackOnlyOnceThePlayerIsFarAway)
        {
            EXPECT_FALSE(shouldReturn({ 0, 0 }, { 0, 200 }));
            EXPECT_FALSE(shouldReturn({ 0, 0 }, { 0, 300 }));
            EXPECT_TRUE(shouldReturn({ 0, 0 }, { 0, 301 }));
        }
    }
}
