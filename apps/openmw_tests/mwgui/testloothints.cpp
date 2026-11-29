#include "apps/openmw/mwgui/loothints.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui;

    std::vector<SDL_GameControllerButton> buttons(const LootHintState& state)
    {
        std::vector<SDL_GameControllerButton> result;
        for (const auto& [button, label] : lootHints(state))
            result.push_back(button);
        return result;
    }

    TEST(MWGuiLootHintsTest, aChestShouldOfferTakingAndSwitchingToYourItems)
    {
        LootHintState chest;
        chest.mHasItem = true;
        chest.mCanPutIn = true;
        EXPECT_EQ(buttons(chest),
            (std::vector{ SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSTICK }));
        chest.mCanTakeAndEquip = true;
        EXPECT_EQ(buttons(chest),
            (std::vector{ SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_X,
                SDL_CONTROLLER_BUTTON_LEFTSTICK }));
    }

    TEST(MWGuiLootHintsTest, aBodyShouldOfferDisposingOfIt)
    {
        LootHintState body;
        body.mHasItem = true;
        body.mCanPutIn = true;
        body.mCanDisposeCorpse = true;
        EXPECT_EQ(buttons(body),
            (std::vector{ SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_BACK,
                SDL_CONTROLLER_BUTTON_LEFTSTICK }));
    }

    TEST(MWGuiLootHintsTest, stealingShouldBeLabelledAsStealing)
    {
        LootHintState owned;
        owned.mHasItem = true;
        owned.mStealing = true;
        owned.mCanTakeAndEquip = true;
        const auto hints = lootHints(owned);
        ASSERT_EQ(hints.size(), 3u);
        EXPECT_EQ(hints[0].second, "#{Interface:LootSteal}");
        EXPECT_EQ(hints[1].second, "#{Interface:LootStealAll}");
        EXPECT_EQ(hints[2].second, "#{Interface:LootStealAndEquip}");
    }

    TEST(MWGuiLootHintsTest, pickpocketingShouldNotOfferTakingEverything)
    {
        LootHintState pockets;
        pockets.mHasItem = true;
        pockets.mStealing = true;
        pockets.mPickpocketing = true;
        EXPECT_EQ(buttons(pockets), std::vector{ SDL_CONTROLLER_BUTTON_A });
    }

    TEST(MWGuiLootHintsTest, yourItemsShouldOnlyOfferPuttingIn)
    {
        LootHintState yours;
        yours.mHasItem = true;
        yours.mYourItems = true;
        yours.mCanPutIn = true;
        yours.mCanTakeAndEquip = true;
        yours.mCanDisposeCorpse = true;
        const auto hints = lootHints(yours);
        ASSERT_EQ(hints.size(), 1u);
        EXPECT_EQ(hints[0].first, SDL_CONTROLLER_BUTTON_A);
        EXPECT_EQ(hints[0].second, "#{Interface:LootPutInAction}");
    }

    TEST(MWGuiLootHintsTest, anEmptyContainerShouldStillOfferSwitchingToYourItems)
    {
        LootHintState chest;
        chest.mCanPutIn = true;
        EXPECT_EQ(buttons(chest), std::vector{ SDL_CONTROLLER_BUTTON_LEFTSTICK });
        LootHintState body = chest;
        body.mCanDisposeCorpse = true;
        EXPECT_EQ(buttons(body), (std::vector{ SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_LEFTSTICK }));
    }

    TEST(MWGuiLootHintsTest, yourItemsWithNothingToPutInShouldOfferNoButtons)
    {
        LootHintState yours;
        yours.mYourItems = true;
        yours.mCanPutIn = true;
        EXPECT_TRUE(lootHints(yours).empty());
    }
}
