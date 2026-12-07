#include "barterquantity.hpp"

namespace MWGui::BarterQuantity
{
    int afterPress(int inDeal, int stack)
    {
        if (inDeal >= stack)
            return 0;
        return inDeal + 1;
    }
}
