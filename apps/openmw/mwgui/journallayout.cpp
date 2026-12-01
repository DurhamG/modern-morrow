#include "journallayout.hpp"

#include <algorithm>

namespace MWGui::JournalLayout
{
    namespace
    {
        constexpr int sPlaceWidth = 170;
        constexpr int sFactionWidth = 180;
        // The parts of the row each column takes at most, which leave a wide screen's columns at their full widths.
        constexpr float sPlaceShare = 0.24f;
        constexpr float sFactionShare = 0.25f;
        // The room at the row's left edge, between the name and the columns, and at the row's right edge.
        constexpr int sNameLeft = 12;
        constexpr int sNameGap = 16;
        constexpr int sRightEdge = 8;
    }

    Columns columns(int rowWidth)
    {
        Columns result;
        result.mPlace = std::min(sPlaceWidth, static_cast<int>(rowWidth * sPlaceShare));
        result.mFaction = std::min(sFactionWidth, static_cast<int>(rowWidth * sFactionShare));
        result.mName = std::max(0, rowWidth - sRightEdge - result.mPlace - result.mFaction - sNameLeft - sNameGap);
        return result;
    }
}
