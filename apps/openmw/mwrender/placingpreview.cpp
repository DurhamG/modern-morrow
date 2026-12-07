#include "placingpreview.hpp"

#include <osg/ComputeBoundsVisitor>
#include <osg/Group>
#include <osg/PositionAttitudeTransform>

#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/sceneutil/lightmanager.hpp>
#include <components/sceneutil/util.hpp>

#include "vismask.hpp"

namespace MWRender
{
    namespace
    {
        // The colour of the shimmer on the copy when the spot doesn't count.
        const osg::Vec4f sRedGlow(1.f, 0.1f, 0.05f, 1.f);

        // An object's turn in the world goes the opposite way around the vertical, as Misc::Convert::makeOsgQuat
        // makes it.
        osg::Quat turn(float yaw)
        {
            return osg::Quat(yaw, osg::Vec3f(0, 0, -1));
        }
    }

    PlacingPreview::PlacingPreview(
        osg::ref_ptr<osg::Group> parent, Resource::ResourceSystem* resourceSystem, VFS::Path::NormalizedView model)
        : mParent(std::move(parent))
        , mTransform(new osg::PositionAttitudeTransform)
    {
        Resource::SceneManager* sceneManager = resourceSystem->getSceneManager();
        mPlain = sceneManager->getInstance(model);
        mRed = sceneManager->getInstance(model);
        SceneUtil::addEnchantedGlow(mRed, resourceSystem, sRedGlow);

        // Rays from the camera leave out effects, so the copy never gets in the way of finding the spot under it.
        mTransform->setNodeMask(Mask_Effect);
        mTransform->addCullCallback(new SceneUtil::LightListCallback);
        mTransform->addChild(mPlain);
        mTransform->addChild(mRed);
        sceneManager->setUpNormalsRTForStateSet(mTransform->getOrCreateStateSet(), false);
        updateMasks();

        mParent->addChild(mTransform);
    }

    PlacingPreview::~PlacingPreview()
    {
        mParent->removeChild(mTransform);
    }

    osg::BoundingBox PlacingPreview::getBounds(float yaw, float scale)
    {
        // The plain copy is measured even while hidden, so its mask is set for the measurement.
        mPlain->setNodeMask(Mask_Effect);
        osg::Matrix matrix = osg::Matrix::scale(scale, scale, scale) * osg::Matrix::rotate(turn(yaw));
        osg::ComputeBoundsVisitor computeBounds;
        computeBounds.setTraversalMask(~static_cast<unsigned int>(Mask_ParticleSystem));
        computeBounds.pushMatrix(matrix);
        mPlain->accept(computeBounds);
        updateMasks();
        return computeBounds.getBoundingBox();
    }

    void PlacingPreview::setPose(const osg::Vec3f& position, float yaw, float scale)
    {
        mTransform->setPosition(position);
        mTransform->setAttitude(turn(yaw));
        mTransform->setScale(osg::Vec3f(scale, scale, scale));
    }

    void PlacingPreview::setAllowed(bool allowed)
    {
        mAllowed = allowed;
        updateMasks();
    }

    void PlacingPreview::setVisible(bool visible)
    {
        mVisible = visible;
        updateMasks();
    }

    void PlacingPreview::updateMasks()
    {
        mPlain->setNodeMask(mVisible && mAllowed ? Mask_Effect : 0);
        mRed->setNodeMask(mVisible && !mAllowed ? Mask_Effect : 0);
    }
}
