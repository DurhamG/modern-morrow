#ifndef MWGUI_DIALOGUELINKS_H
#define MWGUI_DIALOGUELINKS_H

#include <algorithm>
#include <vector>

#include <MyGUI_Types.h>

namespace MWGui
{
    /// The boxes that a topic's blue text in an answer covers, one for each line of the answer it is on, for clicks
    /// and taps on it. cursors holds where the text cursor goes before each of the topic's characters, and after its
    /// last one, as MyGUI places it. A character's box runs from its cursor to the next one. A character at the end
    /// of a line has the next cursor on the next line, so its box is half the line's height wide.
    inline std::vector<MyGUI::IntCoord> dialogueLinkBoxes(const std::vector<MyGUI::IntCoord>& cursors)
    {
        std::vector<MyGUI::IntCoord> boxes;
        for (std::size_t i = 0; i + 1 < cursors.size(); ++i)
        {
            const MyGUI::IntCoord& at = cursors[i];
            const MyGUI::IntCoord& next = cursors[i + 1];
            const int right = next.top == at.top ? next.left : at.left + at.height / 2;
            if (!boxes.empty() && boxes.back().top == at.top)
                boxes.back().width = std::max(boxes.back().width, right - boxes.back().left);
            else
                boxes.emplace_back(at.left, at.top, std::max(0, right - at.left), at.height);
        }
        return boxes;
    }
}

#endif
