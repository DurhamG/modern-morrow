#include "placingrules.hpp"

#include <algorithm>
#include <cmath>

#include <components/misc/mathutil.hpp>

namespace MWGui::Placing
{
    namespace
    {
        constexpr float sMaxSlopeDegrees = 30.f;
        constexpr float sTurnStepDegrees = 45.f;
        // How far the stick has to be pushed before it turns the player.
        constexpr float sStickDeadzone = 0.15f;
    }

    bool isFlatEnough(const osg::Vec3f& normal)
    {
        const float length = normal.length();
        if (length <= 0.f)
            return false;
        const float upness = std::clamp(normal.z() / length, -1.f, 1.f);
        return std::acos(upness) < osg::DegreesToRadians(sMaxSlopeDegrees);
    }

    float reachFromCamera(float cameraDistance)
    {
        return sReach + std::max(0.f, cameraDistance);
    }

    bool isInReach(float distanceFromCamera, float cameraDistance)
    {
        return distanceFromCamera <= reachFromCamera(cameraDistance);
    }

    float turned(float yaw, int steps)
    {
        return static_cast<float>(Misc::normalizeAngle(yaw + steps * osg::DegreesToRadians(sTurnStepDegrees)));
    }

    osg::Vec3f restingOffset(const osg::BoundingBox& bounds)
    {
        if (!bounds.valid())
            return osg::Vec3f();
        const osg::Vec3f centre = bounds.center();
        return osg::Vec3f(-centre.x(), -centre.y(), -bounds.zMin());
    }

    osg::Vec2f stickTurn(
        float stickX, float stickY, float duration, float sensitivity, float yMultiplier, bool invertX, bool invertY)
    {
        const auto past = [](float value) { return std::abs(value) < sStickDeadzone ? 0.f : value; };
        // The same rate as the right stick turns the camera in play, through the mouse manager.
        const float rate = duration * 1000.f * sensitivity / 256.f;
        return osg::Vec2f(
            past(stickX) * rate * (invertX ? -1.f : 1.f), past(stickY) * rate * yMultiplier * (invertY ? -1.f : 1.f));
    }
}
