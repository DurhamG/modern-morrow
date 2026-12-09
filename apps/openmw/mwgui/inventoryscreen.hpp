#ifndef MWGUI_INVENTORYSCREEN_H
#define MWGUI_INVENTORYSCREEN_H

#include <array>
#include <memory>
#include <string>
#include <vector>

#include <MyGUI_Types.h>

#include <components/esm/refid.hpp>

#include "controllerscreen.hpp"
#include "itemmodel.hpp"
#include "placemode.hpp"
#include "quickkeyassigner.hpp"

namespace MyGUI
{
    class ITexture;
    class Widget;
}

namespace MWRender
{
    class InventoryPreview;
}

namespace MWGui
{
    class InventoryItemModel;

    /// The inventory in controller menus mode. Items are sorted into tabs and listed with the stats that matter
    /// for them, and a details panel compares the highlighted item with the equipped one, so the player never
    /// needs a tooltip. See ui-rework/design/inventory.md.
    class InventoryScreen : public ControllerScreen
    {
    public:
        InventoryScreen();
        ~InventoryScreen() override;

        void onOpen() override;
        void onClose() override;
        void onFrame(float duration) override;
        void onInventoryUpdate(const MWWorld::Ptr& ptr) override;
        void clear() override;

    protected:
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
        bool onControllerThumbstickEvent(const SDL_ControllerAxisEvent& arg) override;

    private:
        enum class Tab
        {
            Recent,
            Equipment,
            Consumables,
            Notes,
            Tools,
            Misc,
            // Every item, the heaviest stacks first, to find what weighs the player down.
            Weight,
        };
        static constexpr int sTabCount = 7;
        static constexpr int sAreaCount = 12;

        // Which part of the Equipment tab has the selection.
        enum class Focus
        {
            Areas,
            Slots,
            Items,
        };

        // A line in an item list: a group header, or an item.
        struct Row
        {
            std::string mHeader;
            int mItem = -1;
        };

        std::unique_ptr<InventoryItemModel> mModel;
        std::vector<ItemStack> mItems;
        bool mNeedsUpdate = true;

        Tab mTab = Tab::Equipment;
        std::array<ControllerList, sTabCount> mLists;

        // Each list remembers its own sort order, as a position in the orders the sort button cycles through.
        std::array<int, sTabCount> mTabSort{};
        std::array<int, sAreaCount> mAreaSort{};

        // Equipment tab state
        Focus mFocus = Focus::Areas;
        int mArea = 0;
        int mSlotFocus = 0;
        int mSlotFilter = -1;
        int mPendingRing = -1;
        ControllerList mAreaList;

        // The paper doll on the Equipment tab: the player wearing what they have equipped, drawn into a texture.
        std::unique_ptr<MWRender::InventoryPreview> mPreview;
        std::unique_ptr<MyGUI::ITexture> mPreviewTexture;
        // What the player wore when the doll was last drawn.
        std::vector<MWWorld::Ptr> mDollWorn;

        // The item last highlighted, which is marked as seen once the selection moves off it.
        ESM::RefId mHighlighted;

        HeldDirection mHeldDirection;
        QuickKeyAssigner mQuickKeys;
        int mPendingDropItem = -1;

        // Placing an item in the world. X held on an item for long enough starts it, and a shorter press drops the
        // item. A finger or the mouse button held on an item starts it too, and then the finger or the pointer aims.
        enum class Placer
        {
            Gamepad,
            Finger,
            Mouse,
        };
        PlaceMode mPlacing;
        Placer mPlacer = Placer::Gamepad;
        bool mPlacingShownAllowed = false;
        bool mPlaceHeld = false;
        float mPlaceHeldTime = 0.f;

        // The page that the right stick scrolls in the details panel, such as the book shown in the Notes tab, and
        // how far it is scrolled.
        ESM::RefId mPageItem;
        float mPageScroll = 0.f;
        int mPageScrollMax = 0;
        MyGUI::Widget* mPagePaper = nullptr;
        MyGUI::Widget* mPageScrollThumb = nullptr;
        MyGUI::IntCoord mPageTrack;

        void updateItems();
        void updatePreview();
        void redraw() override;
        void setHighlighted(const ESM::RefId& item);

        std::vector<Row> buildRows();
        std::vector<int> areaItems(int area) const;
        int areaTopItem(int area) const;
        bool areaHasNew(int area) const;

        void drawHeader(int width);
        void drawEquipmentOverview(int width);
        void drawArea(int width);
        void drawList(int x, int y, int w, int h, const std::vector<Row>& rows, ControllerList& list, bool focused);
        /// Returns the bottom of the header.
        int drawDetailsHeader(int x, int y, int w, int h, int item);
        std::vector<ControllerUi::Hint> buttonHints(int item, const std::string& action, bool scroll);
        int drawButtonHints(int x, int y, int w, int h, int item, const std::string& action, bool scroll = false);
        void drawDetails(int x, int y, int w, int h, int item, const std::string& action);
        void drawBook(int x, int y, int w, int h, int item);
        void placePage();
        void scrollPage(float stick, float duration);
        void drawEmptyDetails(int x, int y, int w, int h, const std::string& text);

        void move(int dx, int dy);
        void moveInList(ControllerList& list, const std::vector<Row>& rows, int delta);
        void changeTab(int delta);
        void activate();
        void back();
        void dropFocused();
        bool canQuickKey(int item) const;
        void startQuickKey();
        void cycleSort();

        int& sortIndex();
        int focusedItem();
        int compareSlot(int item) const;
        int compareItem(int item) const;
        std::string actionFor(int item) const;
        void useItem(int item);
        void equipInSlot(int item, int slot);
        void onDropCountChosen(MyGUI::Widget* sender, std::size_t count);
        void dropItem(int item, int count);

        bool canPlaceFocused();
        void startPlacing(int item, Placer placer);
        void updatePlacing(float duration);
        void pointerPlace(float x, float y, bool lifted);
        void finishPlacing();
        void stopPlacing();
        void drawPlacing();
    };
}

#endif
