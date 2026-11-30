#include "apps/openmw/mwrender/worldmaptiles.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWRender::WorldMapTile;

    TEST(MWRenderWorldMapTileTest, theTextureShouldBeTheSmallestPowerOfTwoCoveringTheCell)
    {
        EXPECT_EQ(textureSize(10.f), 32);
        EXPECT_EQ(textureSize(32.f), 32);
        EXPECT_EQ(textureSize(33.f), 64);
        EXPECT_EQ(textureSize(200.f), 256);
        EXPECT_EQ(textureSize(1000.f), 256);
    }

    TEST(MWRenderWorldMapTileTest, theCellShouldBeOpaque)
    {
        EXPECT_FLOAT_EQ(edgeAlpha(0.f, 0.f, 0xff, sFade), 1.f);
        EXPECT_FLOAT_EQ(edgeAlpha(0.5f, 0.5f, 0xff, sFade), 1.f);
        EXPECT_FLOAT_EQ(edgeAlpha(1.f, 1.f, 0xff, sFade), 1.f);
    }

    TEST(MWRenderWorldMapTileTest, pastAnEdgeFacingABareCellThePictureShouldFadeOut)
    {
        // North of the cell is v below 0.
        EXPECT_FLOAT_EQ(edgeAlpha(0.5f, 0.f, North, sFade), 1.f);
        EXPECT_GT(edgeAlpha(0.5f, -0.1f, North, sFade), 0.f);
        EXPECT_LT(edgeAlpha(0.5f, -0.1f, North, sFade), 1.f);
        EXPECT_FLOAT_EQ(edgeAlpha(0.5f, -sFade, North, sFade), 0.f);
        EXPECT_GT(edgeAlpha(1.1f, 0.5f, East, sFade), 0.f);
        EXPECT_GT(edgeAlpha(0.5f, 1.1f, South, sFade), 0.f);
        EXPECT_GT(edgeAlpha(-0.1f, 0.5f, West, sFade), 0.f);
    }

    TEST(MWRenderWorldMapTileTest, pastAnEdgeFacingACellWithATileThePictureShouldBeClear)
    {
        EXPECT_FLOAT_EQ(edgeAlpha(0.5f, -0.1f, East, sFade), 0.f);
        EXPECT_FLOAT_EQ(edgeAlpha(1.1f, 0.5f, North, sFade), 0.f);
        EXPECT_FLOAT_EQ(edgeAlpha(0.5f, 1.1f, 0, sFade), 0.f);
    }

    TEST(MWRenderWorldMapTileTest, pastACornerThePictureShouldFadeRoundItOnlyWhenTheDiagonalCellIsBare)
    {
        EXPECT_GT(edgeAlpha(1.05f, -0.05f, NorthEast, sFade), 0.f);
        EXPECT_FLOAT_EQ(edgeAlpha(1.2f, -0.2f, NorthEast, sFade), 0.f);
        EXPECT_FLOAT_EQ(edgeAlpha(1.05f, -0.05f, North | East, sFade), 0.f);
    }

    TEST(MWRenderWorldMapTileTest, theMarginShouldBeAQuarterOfTheSize)
    {
        EXPECT_EQ(margin(256), 64);
        EXPECT_EQ(margin(32), 8);
    }

    TEST(MWRenderWorldMapTileTest, aFileNameShouldGiveBackItsCell)
    {
        EXPECT_EQ(fileName(-3, -9), "-3_-9.png");
        EXPECT_EQ(cellOfFileName(fileName(-3, -9)), std::make_pair(-3, -9));
        EXPECT_EQ(cellOfFileName(fileName(12, 0)), std::make_pair(12, 0));
        EXPECT_EQ(cellOfFileName("3_4.jpg"), std::nullopt);
        EXPECT_EQ(cellOfFileName("readme.png"), std::nullopt);
        EXPECT_EQ(cellOfFileName("3_.png"), std::nullopt);
        EXPECT_EQ(cellOfFileName("3_4x.png"), std::nullopt);
    }

    TEST(MWRenderWorldMapTileTest, theContentKeyShouldDependOnTheFilesAndTheirOrderButNotTheirCase)
    {
        const std::string vanilla = contentKey({ "Morrowind.esm", "Tribunal.esm" });
        EXPECT_EQ(vanilla.size(), 16u);
        EXPECT_EQ(vanilla, contentKey({ "morrowind.ESM", "tribunal.esm" }));
        EXPECT_NE(vanilla, contentKey({ "Tribunal.esm", "Morrowind.esm" }));
        EXPECT_NE(vanilla, contentKey({ "Morrowind.esm", "Tribunal.esm", "Bloodmoon.esm" }));
    }

    TEST(MWRenderWorldMapTileTest, halvingShouldAverageEachSquareOfFourPixels)
    {
        osg::ref_ptr<osg::Image> image = new osg::Image;
        image->allocateImage(2, 2, 1, GL_RGB, GL_UNSIGNED_BYTE);
        const unsigned char pixels[] = { 0, 10, 100, 4, 10, 100, 8, 10, 100, 12, 10, 100 };
        std::copy(std::begin(pixels), std::end(pixels), image->data());
        const osg::ref_ptr<osg::Image> half = halve(*image);
        ASSERT_EQ(half->s(), 1);
        ASSERT_EQ(half->t(), 1);
        EXPECT_EQ(half->data()[0], 6);
        EXPECT_EQ(half->data()[1], 10);
        EXPECT_EQ(half->data()[2], 100);
    }
}
