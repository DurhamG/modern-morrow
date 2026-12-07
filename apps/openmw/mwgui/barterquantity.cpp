#include "barterquantity.hpp"

#include <algorithm>
#include <cmath>

namespace MWGui::BarterQuantity
{
    namespace
    {
        // The first items a slide counts, and how far the finger moves for each of them.
        constexpr int sCountedItems = 5;
        constexpr float sCountedItemMm = 5.f;
        // How far past those the finger moves for the rest of the stack.
        constexpr float sRestMm = 25.f;
    }

    int afterPress(int inDeal, int stack)
    {
        if (inDeal >= stack)
            return 0;
        return inDeal + 1;
    }

    int afterSlide(int startInDeal, int stack, float mm)
    {
        const float distance = std::abs(mm);
        const float countedMm = sCountedItems * sCountedItemMm;
        int items = 0;
        if (distance < countedMm)
            items = static_cast<int>(distance / sCountedItemMm);
        else
        {
            // The rest of the stack never goes by slower than the first items did.
            const int rest = std::max(1, stack - sCountedItems);
            const float itemMm = std::min(sCountedItemMm, sRestMm / rest);
            items = sCountedItems + static_cast<int>((distance - countedMm) / itemMm);
        }
        const int count = mm < 0 ? startInDeal - items : startInDeal + items;
        return std::clamp(count, 0, stack);
    }
}
