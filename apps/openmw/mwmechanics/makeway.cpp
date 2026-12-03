#include "makeway.hpp"

namespace MWMechanics::MakeWay
{
    namespace
    {
        // How close two actors are when they touch, beyond their two radii. Collisions stop them a little apart.
        constexpr float sTouchGap = 10.f;

        // The room left between the player and someone stepping aside, as the player walks past.
        constexpr float sPassingGap = 16.f;

        // How far short of a spot someone walking there can stop, as a share of their radius. The AI counts a spot as
        // reached from 1.2 radii away, so a step aside aims that much further.
        constexpr float sArrivalSlack = 1.2f;

        // The widest angle between where the player is trying to go and the direction to someone that counts as
        // walking into them, as a cosine. It is 60 degrees.
        constexpr float sWalkingIntoCos = 0.5f;
    }

    bool isWalkingInto(
        osg::Vec2f playerPos, osg::Vec2f heading, float playerRadius, osg::Vec2f actorPos, float actorRadius)
    {
        const osg::Vec2f toActor = actorPos - playerPos;
        const float distance = toActor.length();
        const float headingLength = heading.length();
        if (headingLength <= 0.f || distance <= 0.f)
            return false;
        if (distance > playerRadius + actorRadius + sTouchGap)
            return false;
        return (toActor * heading) / (distance * headingLength) >= sWalkingIntoCos;
    }

    Response respond(const Actor& actor)
    {
        if (actor.mSidesWithPlayer)
            return Response::PassThrough;
        if (actor.mFighting)
            return Response::Stay;
        if (actor.mStandsOrWanders && actor.mCanWalk)
            return Response::StepAside;
        return Response::PassThrough;
    }

    std::array<osg::Vec2f, 2> sideSpots(
        osg::Vec2f playerPos, osg::Vec2f heading, float playerRadius, osg::Vec2f actorPos, float actorRadius)
    {
        osg::Vec2f along = heading;
        along.normalize();
        const osg::Vec2f left(-along.y(), along.x());
        const osg::Vec2f toActor = actorPos - playerPos;
        // The actor keeps how far ahead of the player they are, and moves sideways.
        const osg::Vec2f ahead = playerPos + along * (toActor * along);
        const float sideways = playerRadius + actorRadius + sPassingGap + sArrivalSlack * actorRadius;
        const osg::Vec2f leftSpot = ahead + left * sideways;
        const osg::Vec2f rightSpot = ahead - left * sideways;
        if (toActor * left >= 0.f)
            return { leftSpot, rightSpot };
        return { rightSpot, leftSpot };
    }

    bool areApart(osg::Vec2f playerPos, float playerRadius, osg::Vec2f actorPos, float actorRadius)
    {
        return (actorPos - playerPos).length() > playerRadius + actorRadius + sPassingGap;
    }

    bool shouldReturn(osg::Vec2f home, osg::Vec2f playerPos)
    {
        return (home - playerPos).length() > sReturnDistance;
    }
}
