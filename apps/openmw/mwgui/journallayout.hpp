#ifndef OPENMW_MWGUI_JOURNALLAYOUT_H
#define OPENMW_MWGUI_JOURNALLAYOUT_H

namespace MWGui::JournalLayout
{
    /// How wide the parts of a row of the journal's quest list are.
    struct Columns
    {
        /// The room for the quest's name and the date of its newest entry, at the left of the row.
        int mName = 0;
        /// The Place and Faction columns, at the right of the row.
        int mPlace = 0;
        int mFaction = 0;
    };

    /// The parts of a quest row that is rowWidth wide. The Place and Faction columns are 170 and 180 wide on a wide
    /// screen, and narrower on a narrow one, such as one shaped 4:3, where each takes about a quarter of the row. That
    /// leaves the quest's name more room than the columns would.
    Columns columns(int rowWidth);
}

#endif
