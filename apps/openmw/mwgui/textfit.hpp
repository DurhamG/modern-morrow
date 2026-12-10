#ifndef OPENMW_MWGUI_TEXTFIT_H
#define OPENMW_MWGUI_TEXTFIT_H

#include <algorithm>
#include <functional>
#include <string>
#include <string_view>

namespace MWGui::TextFit
{
    /// The text, or the longest start of it that fits in the width with "..." after it. measure gives the width a text
    /// takes. The text is cut between UTF-8 characters, and the spaces before the "..." are left out. When not even
    /// one character fits, it is "..." alone.
    std::string shorten(std::string_view text, int width, const std::function<int(std::string_view)>& measure);

    /// The text, shortened like shorten, but before its last kept bytes, so they stay whole. For example, "Caius says
    /// one of the Blades under his command, Nightblade Gildan" with " Nightblade Gildan" kept can become "Caius says
    /// one... Nightblade Gildan". When the kept end doesn't fit even after "...", the start is left out, and the end,
    /// without its leading spaces, is shortened like shorten.
    std::string shortenKeepingEnd(
        std::string_view text, std::size_t kept, int width, const std::function<int(std::string_view)>& measure);

    /// The room for a text that starts at left, on a line it shares with a text aligned to the right edge at right,
    /// which is besideWidth wide. A gap keeps them apart. Without a text beside it, the gap isn't needed.
    inline int roomBeside(int left, int right, int besideWidth, int gap)
    {
        return std::max(0, right - left - (besideWidth > 0 ? besideWidth + gap : 0));
    }
}

#endif
