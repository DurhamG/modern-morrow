#ifndef OPENMW_APPS_OPENMW_MWGUI_WORLDITEMMODEL_H
#define OPENMW_APPS_OPENMW_MWGUI_WORLDITEMMODEL_H

#include "itemmodel.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>

#include <components/esm/refid.hpp>

#include <MyGUI_InputManager.h>
#include <MyGUI_RenderManager.h>

#include <optional>
#include <stdexcept>

namespace MWGui
{
    // Makes it possible to use ItemModel::moveItem to move an item from an inventory to the world.
    class WorldItemModel : public ItemModel
    {
        MWWorld::Ptr dropItemImpl(const ItemStack& item, int count, bool copy)
        {
            MWBase::World& world = *MWBase::Environment::get().getWorld();

            const MWWorld::Ptr player = world.getPlayerPtr();

            world.breakInvisibility(player);

            MWWorld::Ptr dropped;
            if (mPlace)
                dropped = world.placeObjectAt(item.mBase, *mPlace, count, copy);
            else if (!mAtFeet && world.canPlaceObject(mCursorX, mCursorY))
                dropped = world.placeObject(item.mBase, mCursorX, mCursorY, count, copy);
            else
                dropped = world.dropObjectOnGround(player, item.mBase, count, copy);

            dropped.getCellRef().setOwner(ESM::RefId());

            return dropped;
        }

    public:
        /// Puts items down at the player's feet.
        WorldItemModel()
            : mAtFeet(true)
        {
        }

        /// Puts items down at the spot under a point on the screen, given from 0 to 1 with (0, 0) the top left
        /// corner, such as the mouse pointer. Where there is no spot an item can go, they go at the player's feet.
        explicit WorldItemModel(float cursorX, float cursorY)
            : mCursorX(cursorX)
            , mCursorY(cursorY)
        {
        }

        /// Puts items down at a spot the caller chose, with a turn, such as where the player placed an item.
        explicit WorldItemModel(const ESM::Position& place)
            : mPlace(place)
        {
        }

        ModelIndex getIndex(const ItemStack& /*item*/) override
        {
            throw std::runtime_error("WorldItemModel::getIndex is not implemented");
        }

        void update() override {}

        size_t getItemCount() override { return 0; }

        ItemStack getItem(ModelIndex /*index*/) override
        {
            throw std::runtime_error("WorldItemModel::getItem is not implemented");
        }

        bool usesContainer(const MWWorld::Ptr&) override { return false; }

    protected:
        MWWorld::Ptr addItem(const ItemStack& item, size_t count, bool /*allowAutoEquip*/) override
        {
            const int prevCount = item.mBase.getCellRef().getCount(false);
            const int intCount = static_cast<int>(count);
            item.mBase.getCellRef().setCount(intCount);
            MWWorld::Ptr ptr = dropItemImpl(item, intCount, false);
            item.mBase.getCellRef().setCount(prevCount);
            return ptr;
        }

        MWWorld::Ptr copyItem(const ItemStack& item, size_t count, bool /*allowAutoEquip*/) override
        {
            return dropItemImpl(item, static_cast<int>(count), true);
        }

        void removeItem(const ItemStack& /*item*/, size_t /*count*/) override
        {
            throw std::runtime_error("WorldItemModel::removeItem is not implemented");
        }

    private:
        float mCursorX = 0.5f;
        float mCursorY = 0.5f;
        std::optional<ESM::Position> mPlace;
        bool mAtFeet = false;
    };
}

#endif
