#ifndef OPENMW_MWGUI_TEXTFIT_H
#define OPENMW_MWGUI_TEXTFIT_H

#include <functional>
#include <string>
#include <string_view>

namespace MWGui::TextFit
{
    /// The text, or the longest start of it that fits in the width with "..." after it. measure gives the width a text
    /// takes. The text is cut between UTF-8 characters, and the spaces before the "..." are left out. When not even
    /// one character fits, it is "..." alone.
    std::string shorten(std::string_view text, int width, const std::function<int(std::string_view)>& measure);
}

#endif
