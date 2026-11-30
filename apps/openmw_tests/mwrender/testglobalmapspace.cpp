#include "apps/openmw/mwrender/globalmap.hpp"

#include <components/misc/constants.hpp>

#include <gtest/gtest.h>

namespace
{
    using namespace MWRender;

    // A map of cells -10 to 9 across and -5 to 4 down, drawn 400 by 200 pixels, so each cell is 20 by 20 pixels.
    const GlobalMapBounds sBounds{ -10, 9, -5, 4, 400, 200 };
    constexpr float sCell = Constants::CellSizeInUnits;

    TEST(MWRenderGlobalMapSpaceTest, theImagesCornersShouldBeTheMapsCorners)
    {
        float x = 0;
        float y = 0;
        globalMapImageToWorld(0, 0, sBounds, x, y);
        EXPECT_FLOAT_EQ(x, -10 * sCell);
        EXPECT_FLOAT_EQ(y, 5 * sCell);
        globalMapImageToWorld(400, 200, sBounds, x, y);
        EXPECT_FLOAT_EQ(x, 10 * sCell);
        EXPECT_FLOAT_EQ(y, -5 * sCell);
    }

    TEST(MWRenderGlobalMapSpaceTest, aPointShouldBeInTheCellDrawnThere)
    {
        // Cell 0, 0 is drawn from 200 to 220 across, and from 80 to 100 down, since the image's top is the north.
        float x = 0;
        float y = 0;
        globalMapImageToWorld(210, 90, sBounds, x, y);
        EXPECT_FLOAT_EQ(x, 0.5f * sCell);
        EXPECT_FLOAT_EQ(y, 0.5f * sCell);
    }
}
