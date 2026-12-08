#ifndef OPENMW_MWGUI_PLACEMODE_H
#define OPENMW_MWGUI_PLACEMODE_H

#include <memory>
#include <optional>

#include <osg/Vec2f>
#include <osg/Vec3f>

#include <components/esm/position.hpp>

#include "../mwworld/ptr.hpp"

namespace MWRender
{
    class PlacingPreview;
}

namespace MWGui
{
    /// Lets the player choose where to put an item down in the world, with a gamepad or by touch. A copy of the item
    /// stands at the spot being aimed at, and the screen that started placing puts the real item there when the
    /// player lets go. See ui-rework/design/placing.md.
    class PlaceMode
    {
    public:
        PlaceMode();
        ~PlaceMode();

        /// Starts placing one of item, turned the way the player faces.
        void start(const MWWorld::Ptr& item);
        void stop();
        bool isActive() const { return mPreview != nullptr; }
        const MWWorld::Ptr& getItem() const { return mItem; }
        /// Whether the spot last aimed at counts.
        bool isAllowed() const { return mAllowed; }

        /// Turns the player, and so the camera, by turn.x() radians to the right and turn.y() radians down.
        void look(const osg::Vec2f& turn);

        /// Turns the item by steps of 45°, positive to the right.
        void turn(int steps);

        /// Finds the spot under a point on the screen, given from 0 to 1 with (0, 0) the top left corner, and moves
        /// the copy there.
        void aim(float x, float y);

        /// Where the item goes and how it is turned, when the spot last aimed at counts. Empty when it doesn't, as
        /// on a wall or out of reach.
        std::optional<ESM::Position> getPlace() const;

    private:
        /// Stands the copy on the spot last aimed at, turned as the item is now.
        void updatePose();

        MWWorld::Ptr mItem;
        std::unique_ptr<MWRender::PlacingPreview> mPreview;
        float mYaw = 0.f;
        float mScale = 1.f;
        bool mHit = false;
        bool mAllowed = false;
        osg::Vec3f mSpot;
    };
}

#endif
