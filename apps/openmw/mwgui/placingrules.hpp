#ifndef OPENMW_MWGUI_PLACINGRULES_H
#define OPENMW_MWGUI_PLACINGRULES_H

#include <osg/BoundingBox>
#include <osg/Vec2f>
#include <osg/Vec3f>

/// The rules for placing an item in the world with a gamepad or by touch. See ui-rework/design/placing.md.
namespace MWGui::Placing
{
    /// How long X is held on an item before placing starts, in seconds. A shorter press drops the item.
    inline constexpr float sHoldSeconds = 0.5f;

    /// How far from the player an item can go, in game units, as when the mouse drops an item in Morrowind.
    inline constexpr float sReach = 200.f;

    /// Whether an item can rest on a surface with this normal: one tilted less than 30°, so not a wall or a steep
    /// slope. The normal doesn't need to be of unit length.
    bool isFlatEnough(const osg::Vec3f& normal);

    /// How much further than the reach the aim looks for a surface. A spot out of reach still shows the item, in red,
    /// so the player can see why it doesn't count.
    inline constexpr float sSearchFactor = 3.f;

    /// How far from the camera a spot can be. The reach counts from the player, and in third person the camera is
    /// further back by cameraDistance.
    float reachFromCamera(float cameraDistance);

    /// Whether a spot this far from the camera is within reach.
    bool isInReach(float distanceFromCamera, float cameraDistance);

    /// The item's turn after the shoulder buttons turn it by steps of 45°, positive to the right. Turns are in
    /// radians, and the result stays between -π and π.
    float turned(float yaw, int steps);

    /// Where an item goes so that it rests on a spot, as a drop puts it: the middle of its bounding box over the
    /// spot, and its bottom on the surface. bounds is the item's box around its own origin, already turned and
    /// scaled. The result is the offset to add to the spot to get the item's origin.
    osg::Vec3f restingOffset(const osg::BoundingBox& bounds);

    /// How far the left stick turns the player in one frame while placing, as the right stick turns the camera in
    /// play: x is the change in the player's turn, and y the change in how far they look down. The stick's x and
    /// y go from -1 to 1, with y positive down. Near the middle, the stick does nothing.
    osg::Vec2f stickTurn(
        float stickX, float stickY, float duration, float sensitivity, float yMultiplier, bool invertX, bool invertY);
}

#endif
