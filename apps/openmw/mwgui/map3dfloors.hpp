#ifndef OPENMW_MWGUI_MAP3DFLOORS_H
#define OPENMW_MWGUI_MAP3DFLOORS_H

#include <algorithm>
#include <cmath>

namespace MWGui
{
    /// Indoors, the 3D map looks at the height of the player's feet, and cuts everything away this far above it, so
    /// the rooms show from above with their ceilings and the floors above gone.
    inline constexpr float sMap3DHeadroom = 200.f;

    /// How far up or down one step of the d-pad moves the 3D map's view indoors, about the height of a storey.
    inline constexpr float sMap3DFloorHeight = 256.f;

    /// The steps the d-pad can move the view indoors, below and above the player's feet, which are step 0.
    struct Map3DFloorSteps
    {
        int mLowest = 0;
        int mHighest = 0;
    };

    /// The steps the view can move to in an interior whose objects reach from `bottom` up to `top`, with the player's
    /// feet at `feet`. The view goes down until it looks at the interior's bottom, and up until the cut is above
    /// everything, which shows the whole interior. Step 0 is always allowed, even when the player is outside the
    /// interior's objects.
    inline Map3DFloorSteps map3DFloorSteps(float feet, float bottom, float top)
    {
        Map3DFloorSteps steps;
        steps.mLowest = std::min(0, static_cast<int>(std::ceil((bottom - feet) / sMap3DFloorHeight)));
        steps.mHighest = std::max(0, static_cast<int>(std::ceil((top - feet - sMap3DHeadroom) / sMap3DFloorHeight)));
        return steps;
    }
}

#endif
