#ifndef OPENMW_MWGUI_BARTERQUANTITY_H
#define OPENMW_MWGUI_BARTERQUANTITY_H

namespace MWGui::BarterQuantity
{
    /// How many of a stack are in a barter deal after A is pressed, or the selected row is tapped. Each press puts one
    /// more in, so a player can buy a few of a stack without the d-pad. Once the whole stack is in the deal, the next
    /// press takes it all back out. A single item goes in and out with each press.
    int afterPress(int inDeal, int stack);
}

#endif
