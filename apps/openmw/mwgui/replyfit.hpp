#ifndef OPENMW_MWGUI_REPLYFIT_H
#define OPENMW_MWGUI_REPLYFIT_H

#include <algorithm>
#include <functional>
#include <span>
#include <vector>

/// How the dialogue panel fits the replies the player can choose from, so that each can be read whole. A list only
/// draws rows that fit in it whole, so a reply taller than the list is split into pages, each a row of its own.
namespace MWGui::ReplyFit
{
    struct TextSize
    {
        int mFontHeight = 0;
        int mLineHeight = 0;
    };

    /// The space above and below a reply's lines, together.
    inline constexpr int sRowPadding = 10;

    inline int rowHeight(int lines, const TextSize& size)
    {
        return lines * size.mLineHeight + sRowPadding;
    }

    /// How many lines of a reply fit in the list.
    inline int maxLines(int listHeight, const TextSize& size)
    {
        return std::max(1, (listHeight - sRowPadding) / size.mLineHeight);
    }

    /// The first of the sizes, which go from large to small, at which the longest reply fits in the list. The last
    /// size when it fits at none of them. longestReply gives how many lines the longest reply takes at a size. All the
    /// replies use one size, so they look alike.
    inline TextSize chooseSize(
        std::span<const TextSize> sizes, int listHeight, const std::function<int(const TextSize&)>& longestReply)
    {
        for (const TextSize& size : sizes)
            if (longestReply(size) <= maxLines(listHeight, size))
                return size;
        return sizes.back();
    }

    /// How many of a reply's lines go on each of its pages, with at most mostLines on one. Each page but the last is
    /// full, so a reply that fits has one page.
    inline std::vector<int> pages(int lines, int mostLines)
    {
        std::vector<int> result;
        for (; lines > mostLines; lines -= mostLines)
            result.push_back(mostLines);
        result.push_back(lines);
        return result;
    }
}

#endif
