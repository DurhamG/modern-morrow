#ifndef GAME_MWMECHANICS_MAKEWAY_H
#define GAME_MWMECHANICS_MAKEWAY_H

#include <array>

#include <osg/Vec2f>

namespace MWMechanics::MakeWay
{
    /// How long the player has to keep walking into someone before they make way, in seconds. Brushing past someone
    /// takes less, so it doesn't move them.
    constexpr float sPushTime = 0.4f;

    /// How long someone has to step aside while the player keeps walking into them, in seconds. After that, the player
    /// slips past them instead, such as when something stops them on the way.
    constexpr float sStepTime = 2.f;

    /// How far the player has to be from where someone stood before they walk back to it, in game units. That is about
    /// four metres, so they don't walk back into the player's way.
    constexpr float sReturnDistance = 300.f;

    /// Whether the player is walking into an actor: touching them, and trying to move towards them. Positions are on
    /// the ground, and heading is the direction the player is trying to move in, which needn't be of length 1. The
    /// radii are the two actors' collision radii.
    bool isWalkingInto(
        osg::Vec2f playerPos, osg::Vec2f heading, float playerRadius, osg::Vec2f actorPos, float actorRadius);

    /// What an actor does when the player keeps walking into them.
    enum class Response
    {
        /// They stay where they are, such as someone fighting the player.
        Stay,
        /// They step out of the player's way, and someone who stands in one place walks back later.
        StepAside,
        /// The player walks through them, such as through the player's own follower.
        PassThrough,
    };

    /// What is known about an actor the player walks into.
    struct Actor
    {
        /// The actor follows the player or is on their side, such as a companion or a summoned creature.
        bool mSidesWithPlayer = false;
        /// The actor is fighting or chasing someone.
        bool mFighting = false;
        /// The actor stands in one place or wanders about, rather than going somewhere, such as following someone
        /// else.
        bool mStandsOrWanders = false;
        /// The actor can walk, rather than being unable to move, such as when paralysed.
        bool mCanWalk = false;
    };

    /// What an actor does when the player keeps walking into them. The player's side is passed through. Someone
    /// fighting stays put, as the player's way past an enemy is a fight. Someone standing or wandering steps aside.
    /// Anyone else, such as someone who can't move or is on their way somewhere, lets the player pass through.
    Response respond(const Actor& actor);

    /// Where an actor could step to, out of the way of the player walking along heading. The spots are beside the
    /// actor, as far from the line the player walks along as it takes for the two to pass each other, and a little
    /// further, as someone walking to a spot stops a little short of it. The side the actor is already on comes first,
    /// as it is the shorter step.
    std::array<osg::Vec2f, 2> sideSpots(
        osg::Vec2f playerPos, osg::Vec2f heading, float playerRadius, osg::Vec2f actorPos, float actorRadius);

    /// Whether the player and an actor the player passed through are far enough apart to bump into each other again,
    /// rather than one ending up inside the other.
    bool areApart(osg::Vec2f playerPos, float playerRadius, osg::Vec2f actorPos, float actorRadius);

    /// Whether someone who stepped aside from where they stand should walk back to it, now that the player is far
    /// enough away from it.
    bool shouldReturn(osg::Vec2f home, osg::Vec2f playerPos);
}

#endif
