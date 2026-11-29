#ifndef OPENMW_MWGUI_LOOTHINTS_H
#define OPENMW_MWGUI_LOOTHINTS_H

#include <string>
#include <utility>
#include <vector>

#include <SDL_gamecontroller.h>

namespace MWGui
{
    /// What the loot panel's button hints depend on.
    struct LootHintState
    {
        /// The panel shows the player's own items, to put one into the container.
        bool mYourItems = false;
        /// An item is focused. An empty list has none, and then only the hints that don't act on an item show.
        bool mHasItem = false;
        /// Taking from this container is stealing, such as from an owned chest or an NPC's pockets.
        bool mStealing = false;
        bool mPickpocketing = false;
        /// The focused item fits a slot, so X can take it and equip it.
        bool mCanTakeAndEquip = false;
        /// The container is a dead body, which Back disposes of.
        bool mCanDisposeCorpse = false;
        /// The player may put items into the container, which the left stick button switches to.
        bool mCanPutIn = false;
    };

    /// The buttons the loot panel hints at, in the order it shows them, each with its label.
    inline std::vector<std::pair<SDL_GameControllerButton, std::string>> lootHints(const LootHintState& state)
    {
        std::vector<std::pair<SDL_GameControllerButton, std::string>> hints;
        if (state.mYourItems && state.mHasItem)
            hints.emplace_back(SDL_CONTROLLER_BUTTON_A, "#{Interface:LootPutInAction}");
        else if (state.mHasItem)
            hints.emplace_back(
                SDL_CONTROLLER_BUTTON_A, state.mStealing ? "#{Interface:LootSteal}" : "#{Interface:LootTake}");
        if (!state.mYourItems && state.mHasItem && !state.mPickpocketing)
            hints.emplace_back(
                SDL_CONTROLLER_BUTTON_Y, state.mStealing ? "#{Interface:LootStealAll}" : "#{Interface:LootTakeAll}");
        if (!state.mYourItems && state.mHasItem && state.mCanTakeAndEquip)
            hints.emplace_back(SDL_CONTROLLER_BUTTON_X,
                state.mStealing ? "#{Interface:LootStealAndEquip}" : "#{Interface:LootTakeAndEquip}");
        if (!state.mYourItems && state.mCanDisposeCorpse)
            hints.emplace_back(SDL_CONTROLLER_BUTTON_BACK, "#{Interface:DisposeOfCorpse}");
        if (!state.mYourItems && state.mCanPutIn)
            hints.emplace_back(SDL_CONTROLLER_BUTTON_LEFTSTICK, "#{Interface:LootYourItems}");
        return hints;
    }
}

#endif
