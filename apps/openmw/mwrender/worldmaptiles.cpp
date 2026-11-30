#include "worldmaptiles.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <system_error>

#include <osgDB/ReaderWriter>
#include <osgDB/Registry>

#include <components/debug/debuglog.hpp>
#include <components/files/conversion.hpp>
#include <components/misc/strings/lower.hpp>
#include <components/sceneutil/workqueue.hpp>

namespace MWRender
{
    namespace WorldMapTile
    {
        int textureSize(float pixelsOnScreen)
        {
            int size = sSmallest;
            while (size < pixelsOnScreen && size < sSize)
                size *= 2;
            return size;
        }

        namespace
        {
            // Rises smoothly from 0 at the edge to 1 at `fade` from it.
            float ramp(float distance, float fade)
            {
                if (fade <= 0.f)
                    return 1.f;
                const float t = std::clamp(distance / fade, 0.f, 1.f);
                return t * t * (3.f - 2.f * t);
            }
        }

        float edgeAlpha(float u, float v, std::uint8_t bareNeighbours, float fade)
        {
            // How far past the cell's edges the point is, across and down, and the neighbour it is over.
            const float across = u < 0.f ? -u : std::max(0.f, u - 1.f);
            const float down = v < 0.f ? -v : std::max(0.f, v - 1.f);
            if (across == 0.f && down == 0.f)
                return 1.f;
            Neighbour neighbour = North;
            if (across == 0.f)
                neighbour = v < 0.f ? North : South;
            else if (down == 0.f)
                neighbour = u < 0.f ? West : East;
            else if (v < 0.f)
                neighbour = u < 0.f ? NorthWest : NorthEast;
            else
                neighbour = u < 0.f ? SouthWest : SouthEast;
            if (!(bareNeighbours & neighbour))
                return 0.f;
            // Past a corner, the fade is round it.
            return ramp(fade - std::hypot(across, down), fade);
        }

        int margin(int size)
        {
            return static_cast<int>(std::lround(size * sFade));
        }

        std::string fileName(int x, int y)
        {
            return std::to_string(x) + "_" + std::to_string(y) + ".png";
        }

        std::optional<std::pair<int, int>> cellOfFileName(const std::string& name)
        {
            constexpr std::string_view extension = ".png";
            if (name.size() <= extension.size()
                || name.compare(name.size() - extension.size(), extension.size(), extension) != 0)
                return std::nullopt;
            const std::string_view stem(name.data(), name.size() - extension.size());
            // The first character can be a minus sign, so the separator is looked for after it.
            const std::size_t separator = stem.find('_', 1);
            if (separator == std::string_view::npos)
                return std::nullopt;
            int x = 0;
            int y = 0;
            const char* xEnd = stem.data() + separator;
            const auto parsedX = std::from_chars(stem.data(), xEnd, x);
            const auto parsedY = std::from_chars(xEnd + 1, stem.data() + stem.size(), y);
            if (parsedX.ec != std::errc() || parsedX.ptr != xEnd || parsedY.ec != std::errc()
                || parsedY.ptr != stem.data() + stem.size())
                return std::nullopt;
            return std::make_pair(x, y);
        }

        std::string contentKey(const std::vector<std::string>& contentFiles)
        {
            // FNV-1a, which gives the same key on every run and platform.
            std::uint64_t hash = 14695981039346656037ull;
            for (const std::string& file : contentFiles)
            {
                for (const char c : Misc::StringUtils::lowerCase(file) + "\n")
                {
                    hash ^= static_cast<unsigned char>(c);
                    hash *= 1099511628211ull;
                }
            }
            constexpr char digits[] = "0123456789abcdef";
            std::string key(16, '0');
            for (int i = 15; i >= 0; --i, hash >>= 4)
                key[i] = digits[hash & 0xf];
            return key;
        }

        osg::ref_ptr<osg::Image> halve(const osg::Image& image)
        {
            const int channels = image.getPixelFormat() == GL_RGBA ? 4 : 3;
            const int width = std::max(1, image.s() / 2);
            const int height = std::max(1, image.t() / 2);
            osg::ref_ptr<osg::Image> result = new osg::Image;
            result->allocateImage(width, height, 1, image.getPixelFormat(), GL_UNSIGNED_BYTE);
            for (int y = 0; y < height; ++y)
            {
                const unsigned char* top = image.data(0, std::min(2 * y, image.t() - 1));
                const unsigned char* bottom = image.data(0, std::min(2 * y + 1, image.t() - 1));
                unsigned char* out = result->data(0, y);
                for (int x = 0; x < width; ++x)
                {
                    const int left = std::min(2 * x, image.s() - 1) * channels;
                    const int right = std::min(2 * x + 1, image.s() - 1) * channels;
                    for (int c = 0; c < channels; ++c)
                        out[x * channels + c] = static_cast<unsigned char>(
                            (top[left + c] + top[right + c] + bottom[left + c] + bottom[right + c] + 2) / 4);
                }
            }
            return result;
        }
    }

    namespace
    {
        osgDB::ReaderWriter* pngReaderWriter()
        {
            return osgDB::Registry::instance()->getReaderWriterForExtension("png");
        }
    }

    // Reads a cell's picture, from memory or from its file, shrinks it to the size asked for, and fades its edges.
    struct WorldMapTiles::Load final : public SceneUtil::WorkItem
    {
        osg::ref_ptr<osg::Image> mSource;
        std::filesystem::path mPath;
        int mSize = WorldMapTile::sSize;
        std::uint8_t mBare = 0;
        osg::ref_ptr<osg::Image> mResult;

        void doWork() override
        {
            osg::ref_ptr<osg::Image> image = mSource;
            if (image == nullptr)
            {
                osgDB::ReaderWriter* readerWriter = pngReaderWriter();
                std::ifstream stream(mPath, std::ios::binary);
                if (readerWriter == nullptr || !stream)
                    return;
                osgDB::ReaderWriter::ReadResult result = readerWriter->readImage(stream);
                if (!result.success())
                {
                    Log(Debug::Warning) << "Can't read the world map picture " << Files::pathToUnicodeString(mPath)
                                        << ": " << result.message();
                    return;
                }
                image = result.getImage();
            }
            if (image->getDataType() != GL_UNSIGNED_BYTE
                || (image->getPixelFormat() != GL_RGB && image->getPixelFormat() != GL_RGBA))
                return;
            while (image->s() > mSize)
                image = WorldMapTile::halve(*image);

            // The picture with a margin all round, which fades out where the neighbour has no tile. A margin pixel
            // beside an edge is the average of the edge pixels near it, over a width that grows with its distance from
            // the edge, so the colours soften as they fade rather than streak. Past a corner, it is the corner pixel.
            // The rows run from south to north, as OpenGL's do.
            const int size = image->s();
            const int margin = WorldMapTile::margin(size);
            const int total = size + 2 * margin;
            // The running sums of each edge's pixels: the first and last rows, and the first and last columns.
            std::vector<int> sums[4];
            for (int edge = 0; edge < 4; ++edge)
            {
                sums[edge].assign(static_cast<std::size_t>((size + 1) * 3), 0);
                for (int i = 0; i < size; ++i)
                {
                    const int column = edge < 2 ? i : (edge == 2 ? 0 : size - 1);
                    const int row = edge < 2 ? (edge == 0 ? 0 : size - 1) : i;
                    const unsigned char* pixel = image->data(column, row);
                    for (int c = 0; c < 3; ++c)
                        sums[edge][(i + 1) * 3 + c] = sums[edge][i * 3 + c] + pixel[c];
                }
            }
            const auto edgeAverage = [&](int edge, int at, int radius, int channel) {
                const int first = std::max(0, at - radius);
                const int last = std::min(size - 1, at + radius);
                const std::vector<int>& sum = sums[edge];
                return (sum[(last + 1) * 3 + channel] - sum[first * 3 + channel]) / (last - first + 1);
            };
            osg::ref_ptr<osg::Image> faded = new osg::Image;
            faded->allocateImage(total, total, 1, GL_RGBA, GL_UNSIGNED_BYTE);
            for (int row = 0; row < total; ++row)
            {
                unsigned char* out = faded->data(0, row);
                const int insideRow = row - margin;
                const float v = 1.f - (insideRow + 0.5f) / size;
                for (int column = 0; column < total; ++column)
                {
                    const int insideColumn = column - margin;
                    const float u = (insideColumn + 0.5f) / size;
                    float alpha = WorldMapTile::edgeAlpha(u, v, mBare, WorldMapTile::sFade);
                    const bool rowInside = insideRow >= 0 && insideRow < size;
                    const bool columnInside = insideColumn >= 0 && insideColumn < size;
                    // Beside a neighbour with a tile, the first pixel past the edge repeats the edge, so filtering
                    // doesn't blend the edge with the clear margin and leave a line between the two tiles.
                    const bool touching
                        = insideRow >= -1 && insideRow <= size && insideColumn >= -1 && insideColumn <= size;
                    if (alpha == 0.f && touching)
                        alpha = 1.f;
                    unsigned char* pixel = out + column * 4;
                    pixel[3] = static_cast<unsigned char>(std::lround(255.f * alpha));
                    if (alpha == 0.f)
                        std::fill(pixel, pixel + 3, 0);
                    else if (rowInside && columnInside)
                    {
                        const unsigned char* in = image->data(insideColumn, insideRow);
                        std::copy(in, in + 3, pixel);
                    }
                    else if (columnInside)
                    {
                        const int edge = insideRow < 0 ? 0 : 1;
                        const int distance = insideRow < 0 ? -insideRow : insideRow - size + 1;
                        for (int c = 0; c < 3; ++c)
                            pixel[c] = static_cast<unsigned char>(edgeAverage(edge, insideColumn, distance, c));
                    }
                    else if (rowInside)
                    {
                        const int edge = insideColumn < 0 ? 2 : 3;
                        const int distance = insideColumn < 0 ? -insideColumn : insideColumn - size + 1;
                        for (int c = 0; c < 3; ++c)
                            pixel[c] = static_cast<unsigned char>(edgeAverage(edge, insideRow, distance, c));
                    }
                    else
                    {
                        const unsigned char* in
                            = image->data(std::clamp(insideColumn, 0, size - 1), std::clamp(insideRow, 0, size - 1));
                        std::copy(in, in + 3, pixel);
                    }
                }
            }
            mResult = faded;
        }
    };

    struct WorldMapTiles::Save final : public SceneUtil::WorkItem
    {
        osg::ref_ptr<osg::Image> mImage;
        std::filesystem::path mPath;
        std::pair<int, int> mCell;

        void doWork() override
        {
            osgDB::ReaderWriter* readerWriter = pngReaderWriter();
            if (readerWriter == nullptr)
                return;
            std::error_code error;
            std::filesystem::create_directories(mPath.parent_path(), error);
            std::ofstream stream(mPath, std::ios::binary);
            if (!stream || !readerWriter->writeImage(*mImage, stream).success())
                Log(Debug::Warning) << "Can't write the world map picture " << Files::pathToUnicodeString(mPath);
        }
    };

    WorldMapTiles::WorldMapTiles(std::shared_ptr<SceneUtil::WorkQueue> workQueue)
        : mWorkQueue(std::move(workQueue))
    {
    }

    WorldMapTiles::~WorldMapTiles()
    {
        for (const auto& save : mSaving)
            save->waitTillDone();
        for (const auto& [key, load] : mLoading)
            load->waitTillDone();
    }

    void WorldMapTiles::setFolder(const std::filesystem::path& folder)
    {
        if (folder == mFolder)
            return;
        mFolder = folder;
        mCells.clear();
        mTextures.clear();
        mLoading.clear();
        mStored.clear();
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(folder, error))
            if (const auto cell = WorldMapTile::cellOfFileName(Files::pathToUnicodeString(entry.path().filename())))
                mCells.insert(*cell);
        mChanged = true;
    }

    bool WorldMapTiles::has(int x, int y) const
    {
        return mCells.contains({ x, y });
    }

    void WorldMapTiles::store(int x, int y, osg::ref_ptr<osg::Image> image)
    {
        if (mFolder.empty() || image == nullptr)
            return;
        mCells.insert({ x, y });
        mStored[{ x, y }] = image;
        // The cell's textures show the old picture.
        std::erase_if(mTextures,
            [&](const auto& entry) { return std::get<0>(entry.first) == x && std::get<1>(entry.first) == y; });
        std::erase_if(mLoading,
            [&](const auto& entry) { return std::get<0>(entry.first) == x && std::get<1>(entry.first) == y; });
        auto save = std::make_shared<Save>();
        save->mImage = image;
        save->mPath = mFolder / WorldMapTile::fileName(x, y);
        save->mCell = { x, y };
        mWorkQueue->addWorkItem(save);
        mSaving.push_back(save);
        mChanged = true;
    }

    osg::ref_ptr<osg::Texture2D> WorldMapTiles::get(int x, int y, int size, std::uint8_t bareNeighbours)
    {
        const Key key{ x, y, size, bareNeighbours };
        mUsed.insert(key);
        if (const auto found = mTextures.find(key); found != mTextures.end())
            return found->second;
        if (!has(x, y) || mLoading.contains(key))
            return nullptr;
        auto load = std::make_shared<Load>();
        if (const auto stored = mStored.find({ x, y }); stored != mStored.end())
            load->mSource = stored->second;
        load->mPath = mFolder / WorldMapTile::fileName(x, y);
        load->mSize = size;
        load->mBare = bareNeighbours;
        mWorkQueue->addWorkItem(load);
        mLoading.emplace(key, std::move(load));
        return nullptr;
    }

    bool WorldMapTiles::update()
    {
        for (auto it = mLoading.begin(); it != mLoading.end();)
        {
            if (!it->second->isDone())
            {
                ++it;
                continue;
            }
            if (it->second->mResult != nullptr)
            {
                osg::ref_ptr<osg::Texture2D> texture = new osg::Texture2D(it->second->mResult);
                texture->setWrap(osg::Texture::WRAP_S, osg::Texture::CLAMP_TO_EDGE);
                texture->setWrap(osg::Texture::WRAP_T, osg::Texture::CLAMP_TO_EDGE);
                texture->setFilter(osg::Texture::MIN_FILTER, osg::Texture::LINEAR);
                texture->setFilter(osg::Texture::MAG_FILTER, osg::Texture::LINEAR);
                texture->setResizeNonPowerOfTwoHint(false);
                mTextures[it->first] = texture;
                mChanged = true;
            }
            it = mLoading.erase(it);
        }
        for (auto it = mSaving.begin(); it != mSaving.end();)
        {
            if (!(*it)->isDone())
            {
                ++it;
                continue;
            }
            // A newer picture of the cell may have been stored since, and is still being written.
            if (const auto stored = mStored.find((*it)->mCell);
                stored != mStored.end() && stored->second == (*it)->mImage)
                mStored.erase(stored);
            it = mSaving.erase(it);
        }
        const bool changed = mChanged;
        mChanged = false;
        return changed;
    }

    void WorldMapTiles::trim()
    {
        std::erase_if(mTextures, [&](const auto& entry) { return !mUsed.contains(entry.first); });
        std::erase_if(mLoading, [&](const auto& entry) { return !mUsed.contains(entry.first); });
        mUsed.clear();
    }
}
