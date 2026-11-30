#ifndef OPENMW_MWRENDER_WORLDMAPTILES_H
#define OPENMW_MWRENDER_WORLDMAPTILES_H

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <osg/Image>
#include <osg/Texture2D>
#include <osg/ref_ptr>

namespace SceneUtil
{
    class WorkQueue;
    class WorkItem;
}

namespace MWRender
{
    /// The rules for the sharp pictures of explored cells that the world map shows when zoomed in.
    namespace WorldMapTile
    {
        /// The size of a tile's picture on disk, in pixels, and the most pixels a cell covers on the world map.
        constexpr int sSize = 256;
        /// The smallest picture the world map loads.
        constexpr int sSmallest = 32;
        /// How far past a cell's edge, as a share of the cell, its picture fades out into a neighbour without a tile.
        /// A tile's texture has a margin this wide all round, which is clear where the neighbour has a tile.
        constexpr float sFade = 0.25f;

        /// A cell's neighbours, as bits, for the ones without a tile shown.
        enum Neighbour : std::uint8_t
        {
            North = 1,
            East = 2,
            South = 4,
            West = 8,
            NorthEast = 16,
            SouthEast = 32,
            SouthWest = 64,
            NorthWest = 128,
        };

        /// The picture size to load for a cell that covers this many pixels on screen: the smallest power of two that
        /// is at least that many, from sSmallest to sSize.
        int textureSize(float pixelsOnScreen);

        /// How opaque a tile is at a point, u across from the cell's west edge, where it is 0, to its east edge, where
        /// it is 1, and v down from its north edge to its south edge. The cell itself is opaque. Past an edge or corner
        /// that faces a neighbour without a tile, the picture fades out over `fade` of a cell, so it blends into the
        /// map there. Past one that faces a neighbour with a tile, it is clear, since that neighbour shows there.
        float edgeAlpha(float u, float v, std::uint8_t bareNeighbours, float fade);

        /// The width of the margin round a tile's texture of a size, in pixels.
        int margin(int size);

        /// The name of a cell's picture in the cache folder, such as "-3_-9.png", and the cell a name is for.
        std::string fileName(int x, int y);
        std::optional<std::pair<int, int>> cellOfFileName(const std::string& name);

        /// A short name for a set of content files, so each load order keeps its own pictures. It doesn't change
        /// between runs or with the case of the names.
        std::string contentKey(const std::vector<std::string>& contentFiles);

        /// Halves an RGB or RGBA picture's width and height, averaging each square of four pixels.
        osg::ref_ptr<osg::Image> halve(const osg::Image& image);
    }

    /// The sharp pictures of explored cells, kept as files on disk so they last between games and sessions. The world
    /// map loads them in the background, at the size its zoom needs, with their edges faded by the neighbours.
    class WorldMapTiles
    {
    public:
        explicit WorldMapTiles(std::shared_ptr<SceneUtil::WorkQueue> workQueue);
        ~WorldMapTiles();

        /// Uses the pictures in a folder, and finds which cells have one.
        void setFolder(const std::filesystem::path& folder);

        bool has(int x, int y) const;

        /// Keeps a cell's picture, sSize pixels square, written to disk in the background.
        void store(int x, int y, osg::ref_ptr<osg::Image> image);

        /// A cell's picture at a size, with the edges facing the bare neighbours faded, or nothing until it loads.
        osg::ref_ptr<osg::Texture2D> get(int x, int y, int size, std::uint8_t bareNeighbours);

        /// Makes textures of the pictures that finished loading. Returns whether any picture was stored or loaded since
        /// the last call, so the world map shows it.
        bool update();

        /// Forgets the textures that weren't asked for since the last call, and the requests for them.
        void trim();

    private:
        struct Load;
        struct Save;
        using Key = std::tuple<int, int, int, std::uint8_t>;

        std::shared_ptr<SceneUtil::WorkQueue> mWorkQueue;
        std::filesystem::path mFolder;
        std::set<std::pair<int, int>> mCells;
        std::map<Key, osg::ref_ptr<osg::Texture2D>> mTextures;
        std::map<Key, std::shared_ptr<Load>> mLoading;
        std::set<Key> mUsed;
        // Pictures stored this session, kept until they are written, so loading one doesn't race the write.
        std::map<std::pair<int, int>, osg::ref_ptr<osg::Image>> mStored;
        std::vector<std::shared_ptr<Save>> mSaving;
        bool mChanged = false;
    };
}

#endif
