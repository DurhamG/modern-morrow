#ifndef MWINPUT_MENUPOINTER_H
#define MWINPUT_MENUPOINTER_H

#include <optional>

namespace MWInput
{
    /// How long the controller menus keep showing the mouse pointer after the mouse was last used in them, in seconds.
    inline constexpr float sMenuPointerShowSeconds = 3.f;

    /// Whether the controller menus show the mouse pointer, from how long ago the mouse was last moved, clicked or
    /// turned in them, in seconds. It is none when the mouse hasn't been used since the menus opened. Nothing else
    /// hides the pointer while it shows, such as a controller's buttons.
    inline bool menuPointerShown(std::optional<float> secondsSinceMouseUsed)
    {
        return secondsSinceMouseUsed.has_value() && *secondsSinceMouseUsed < sMenuPointerShowSeconds;
    }
}

#endif
