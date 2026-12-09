#include "apps/openmw/mwgui/consumablegroups.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui;

    TEST(MWGuiConsumableGroupsTest, effectGroupsShouldBeInTheOrderOfTheirNames)
    {
        EXPECT_TRUE(consumableGroupBefore({ false, "Fortify Strength" }, { false, "Restore Health" }));
        EXPECT_FALSE(consumableGroupBefore({ false, "Restore Health" }, { false, "Fortify Strength" }));
    }

    TEST(MWGuiConsumableGroupsTest, ingredientsShouldComeAfterEveryEffect)
    {
        EXPECT_TRUE(consumableGroupBefore({ false, "Water Walking" }, { true, "" }));
        EXPECT_FALSE(consumableGroupBefore({ true, "" }, { false, "Water Walking" }));
    }

    TEST(MWGuiConsumableGroupsTest, itemsWithNoEffectShouldComeBeforeTheIngredients)
    {
        EXPECT_TRUE(consumableGroupBefore({ false, "" }, { true, "" }));
    }

    TEST(MWGuiConsumableGroupsTest, theIngredientsShouldBeOneGroup)
    {
        EXPECT_FALSE(consumableGroupBefore({ true, "" }, { true, "" }));
    }
}
