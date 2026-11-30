#ifndef GAME_RENDER_GLOBALMAP_H
#define GAME_RENDER_GLOBALMAP_H

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <osg/ref_ptr>

namespace osg
{
    class Texture2D;
    class Image;
    class Group;
    class Camera;
}

namespace MyGUI
{
    class ITexture;
}

namespace ESM
{
    struct GlobalMap;
}

namespace SceneUtil
{
    class WorkQueue;
}

namespace MWRender
{

    class CreateMapWorkItem;
    class LocalMap;

    /// The cells the world map covers, from minX to maxX and minY to maxY, and its image's size in pixels.
    struct GlobalMapBounds
    {
        int mMinX = 0;
        int mMaxX = 0;
        int mMinY = 0;
        int mMaxY = 0;
        int mWidth = 0;
        int mHeight = 0;
    };

    /// The place in the world, x and y, that shows at a point of the world map's image. The image's top shows the
    /// north of the map, which is the highest y.
    void globalMapImageToWorld(float imageX, float imageY, const GlobalMapBounds& bounds, float& worldX, float& worldY);

    class WorldMapTiles;

    class GlobalMap
    {
    public:
        GlobalMap(osg::Group* root, const std::shared_ptr<SceneUtil::WorkQueue>& workQueue);
        ~GlobalMap();

        void render();

        int getWidth() const { return mWidth; }
        int getHeight() const { return mHeight; }

        void worldPosToImageSpace(float x, float z, float& imageX, float& imageY);

        /// The place in the world that shows at a point of the map's image, the reverse of worldPosToImageSpace.
        void imageSpaceToWorldPos(float imageX, float imageY, float& x, float& z) const;

        void exploreCell(int cellX, int cellY, LocalMap& localMap);

        /// Whether the overlay shows a cell as explored. A cell that is all water never shows as explored, since the
        /// overlay leaves water out.
        bool isExplored(int cellX, int cellY);

        /// The cells the map covers.
        GlobalMapBounds getBounds() const { return { mMinX, mMaxX, mMinY, mMaxY, mWidth, mHeight }; }

        /// The sharp pictures of explored cells, which exploring a cell keeps.
        WorldMapTiles& getTiles() { return *mTiles; }

        /// Clears the overlay
        void clear();

        /**
         * Removes cameras that have already been rendered. Should be called every frame to ensure that
         * we do not render the same map more than once. Note, this cleanup is difficult to implement in an
         * automated fashion, since we can't alter the scene graph structure from within an update callback.
         */
        void cleanupCameras();

        void removeCamera(osg::Camera* cam);

        bool copyResult(osg::Camera* cam, unsigned int frame);

        /**
         * Mark a camera for cleanup in the next update. For internal use only.
         */
        void markForRemoval(osg::Camera* camera);

        void write(ESM::GlobalMap& map);
        void read(ESM::GlobalMap& map);

        std::unique_ptr<MyGUI::ITexture> makeBaseGuiTexture();
        std::unique_ptr<MyGUI::ITexture> makeOverlayGuiTexture();

        void ensureLoaded();

        void asyncWritePng();

    private:
        struct WritePng;

        /**
         * Request rendering a 2d quad onto mOverlayTexture.
         * x, y, width and height are the destination coordinates (top-left coordinate origin)
         * @param cpuCopy copy the resulting render onto mOverlayImage as well?
         */
        void requestOverlayTextureUpdate(int x, int y, int width, int height, osg::ref_ptr<osg::Texture2D> texture,
            bool clear, bool cpuCopy, float srcLeft = 0.f, float srcTop = 0.f, float srcRight = 1.f,
            float srcBottom = 1.f);

        /// Renders a cell's local map picture at the tiles' size, and keeps it once it is copied back.
        void requestTileCapture(int cellX, int cellY, osg::ref_ptr<osg::Texture2D> localMapTexture);

        osg::ref_ptr<osg::Group> mRoot;

        typedef std::vector<osg::ref_ptr<osg::Camera>> CameraVector;
        CameraVector mActiveCameras;

        CameraVector mCamerasPendingRemoval;

        struct ImageDest
        {
            osg::ref_ptr<osg::Image> mImage;
            int mX = 0;
            int mY = 0;
            unsigned int mFrameDone = 0;
            // The cell whose tile this is, rather than a part of the overlay.
            std::optional<std::pair<int, int>> mTile;
        };

        typedef std::map<osg::ref_ptr<osg::Camera>, ImageDest> ImageDestMap;

        ImageDestMap mPendingImageDest;

        osg::ref_ptr<osg::Texture2D> mBaseTexture;
        osg::ref_ptr<osg::Texture2D> mAlphaTexture;

        // GPU copy of overlay
        // Note, uploads are pushed through a Camera, instead of through mOverlayImage
        osg::ref_ptr<osg::Texture2D> mOverlayTexture;

        // CPU copy of overlay
        osg::ref_ptr<osg::Image> mOverlayImage;

        std::shared_ptr<SceneUtil::WorkQueue> mWorkQueue;
        std::shared_ptr<CreateMapWorkItem> mWorkItem;
        std::shared_ptr<WritePng> mWritePng;

        int mWidth;
        int mHeight;

        int mMinX, mMaxX, mMinY, mMaxY;

        std::unique_ptr<WorldMapTiles> mTiles;
        // Which cells the overlay shows as explored, one byte for each cell from the south-west, row by row, worked
        // out again when the overlay changes.
        std::vector<std::uint8_t> mExplored;
        bool mExploredChanged = true;
    };

}

#endif
