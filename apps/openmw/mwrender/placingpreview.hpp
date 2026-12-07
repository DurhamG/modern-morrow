#ifndef OPENMW_MWRENDER_PLACINGPREVIEW_H
#define OPENMW_MWRENDER_PLACINGPREVIEW_H

#include <osg/BoundingBox>
#include <osg/ref_ptr>

#include <components/vfs/pathutil.hpp>

namespace osg
{
    class Group;
    class Node;
    class PositionAttitudeTransform;
}

namespace Resource
{
    class ResourceSystem;
}

namespace MWRender
{
    /// A copy of an item's model, shown in the scene while the player chooses where to put the item down. It is for
    /// display only. It has no collision, rays from the camera pass through it, and the game's scripts don't see it.
    /// A red copy shows instead when the spot doesn't count.
    class PlacingPreview
    {
    public:
        PlacingPreview(
            osg::ref_ptr<osg::Group> parent, Resource::ResourceSystem* resourceSystem, VFS::Path::NormalizedView model);
        ~PlacingPreview();

        PlacingPreview(const PlacingPreview&) = delete;
        PlacingPreview& operator=(const PlacingPreview&) = delete;

        /// The box around the model's origin once it is turned by yaw radians and scaled, as an object in the world
        /// is. It is worked out the same way as when a drop puts an item on a spot, with particles left out.
        osg::BoundingBox getBounds(float yaw, float scale);

        /// Puts the model's origin at position, turned by yaw radians as an object in the world is, and scaled.
        void setPose(const osg::Vec3f& position, float yaw, float scale);

        /// Shows the plain copy when allowed is true, and the red one when it is false.
        void setAllowed(bool allowed);

        void setVisible(bool visible);

    private:
        osg::ref_ptr<osg::Group> mParent;
        osg::ref_ptr<osg::PositionAttitudeTransform> mTransform;
        osg::ref_ptr<osg::Node> mPlain;
        osg::ref_ptr<osg::Node> mRed;
        bool mAllowed = true;
        bool mVisible = true;

        void updateMasks();
    };
}

#endif
