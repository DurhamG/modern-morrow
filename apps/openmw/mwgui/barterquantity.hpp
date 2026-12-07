#ifndef OPENMW_MWGUI_BARTERQUANTITY_H
#define OPENMW_MWGUI_BARTERQUANTITY_H

namespace MWGui::BarterQuantity
{
    /// How many of a stack are in a barter deal after A is pressed, or the selected row is tapped. Each press puts one
    /// more in, so a player can buy a few of a stack without the d-pad. Once the whole stack is in the deal, the next
    /// press takes it all back out. A single item goes in and out with each press.
    int afterPress(int inDeal, int stack);

    /// How many of a stack are in a barter deal while a finger slides sideways along its row. startInDeal is how many
    /// were in when the slide started, and mm is how far the finger has moved since it went down, in millimetres on
    /// the glass, positive to the right. Right puts more in and left takes them out. The first five items take 5 mm
    /// each, so a few can be counted out exactly. Past that, the rest of the stack goes by over the next 25 mm, so even
    /// a stack of hundreds of arrows goes in with one slide. The count stays between none and the whole stack.
    int afterSlide(int startInDeal, int stack, float mm);
}

#endif
