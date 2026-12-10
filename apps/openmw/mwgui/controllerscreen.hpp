#ifndef MWGUI_CONTROLLERSCREEN_H
#define MWGUI_CONTROLLERSCREEN_H

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <MyGUI_Colour.h>
#include <MyGUI_TextBox.h>
#include <SDL_gamecontroller.h>

#include "listscroll.hpp"
#include "windowbase.hpp"

namespace MyGUI
{
    class ImageBox;
}

namespace ESM
{
    struct EffectList;
    struct MagicEffect;
}

namespace MWWorld
{
    class Ptr;
}

namespace MWGui
{
    /// A full screen menu in controller menus mode, such as the inventory or the magic screen. It fills the screen
    /// below the tab bar, on a canvas 720 units tall, and builds its widgets in code each time it redraws.
    class ControllerScreen : public WindowBase
    {
    public:
        ControllerScreen();

        void onResChange(int width, int height) override;

    protected:
        void setActiveControllerWindow(bool active) override;

        virtual void redraw() = 0;

        /// Destroys the widgets of the last redraw, and returns a new, empty canvas. The canvas has the screen's dark
        /// background, unless background is false, which lets the world show through.
        MyGUI::Widget* clearContent(bool background = true);

        MyGUI::Widget* mContent = nullptr;
    };

    /// Reads the d-pad and the left stick. Reports a direction when one is first pressed, then again and again while
    /// it is held.
    class HeldDirection
    {
    public:
        /// Returns true when the selection should move by dx and dy.
        bool update(float duration, int& dx, int& dy);
        void reset();

    private:
        int mX = 0;
        int mY = 0;
        float mRepeatTimer = 0.f;
    };

    /// Sizes, colours and drawing functions the controller screens share, so they look alike.
    namespace ControllerUi
    {
        // The tab bar overlay covers the top 44 units of the canvas. The screen's own tabs sit below it.
        inline constexpr int sTabBarHeight = 44;
        inline constexpr int sMargin = 32;
        inline constexpr int sContentTop = 110;
        inline constexpr int sContentBottomMargin = 24;

        inline constexpr int sFontSmall = 15;
        inline constexpr int sFontNormal = 18;
        inline constexpr int sFontLarge = 22;
        inline constexpr int sFontTitle = 26;

        inline constexpr float sStickDeadzone = 0.15f;

        inline const MyGUI::Colour sTextColour = MyGUI::Colour::parse("#caa560");
        inline const MyGUI::Colour sBrightColour = MyGUI::Colour::parse("#dfc99f");
        inline const MyGUI::Colour sDimColour = MyGUI::Colour::parse("#8c7a55");
        inline const MyGUI::Colour sActiveColour = MyGUI::Colour::White;
        inline const MyGUI::Colour sAccentColour = MyGUI::Colour::parse("#caa560");
        inline const MyGUI::Colour sNewColour = MyGUI::Colour::parse("#7fb3ff");
        inline const MyGUI::Colour sBetterColour = MyGUI::Colour::parse("#7fd36b");
        inline const MyGUI::Colour sWorseColour = MyGUI::Colour::parse("#e0675a");
        inline const MyGUI::Colour sPanelColour = MyGUI::Colour::parse("#15120c");
        inline const MyGUI::Colour sIconBackColour = MyGUI::Colour::parse("#1a1610");

        /// Hides a window that a controller screen or panel shows instead, while the window keeps working.
        void hideWindow(MyGUI::Widget* mainWidget);

        /// Creates a hidden widget covering a layer, for drawing a panel on. Returns nullptr when the layer is
        /// missing, or when controller menus mode is off.
        MyGUI::Widget* createPanelRoot(const std::string& layer);

        /// Clears a panel's widget and sizes it to its layer, for drawing the panel again.
        void clearPanel(MyGUI::Widget* root);

        /// Where drawProgressPanel puts its panel.
        enum class ProgressPlacement
        {
            Middle,
            Bottom,
            /// A smaller panel in the bottom right corner, for something brief during play, such as saving.
            BottomRight,
        };

        /// Draws a label and a progress bar on a small panel of their own, such as while resting.
        void drawProgressPanel(MyGUI::Widget* root, const std::string& label, float fraction,
            ProgressPlacement placement = ProgressPlacement::Middle);

        /// Escapes text, such as an item name, that can contain characters MyGUI reads as colour codes.
        std::string escaped(std::string_view text);

        /// Replaces "#{...}" strings with their localised text, so the length of the text is known before it is
        /// wrapped.
        std::string localised(const std::string& text);

        /// The text a caption with tags shows, with its "#{...}" strings localised and its escapes and colours taken
        /// out, such as for shortening with addFittedText.
        std::string plainText(const std::string& caption);

        /// Formats a number with at most two decimals, and none for whole numbers.
        std::string formatNumber(float value);

        MyGUI::ImageBox* addRect(
            MyGUI::Widget* parent, int x, int y, int w, int h, const MyGUI::Colour& colour, float alpha = 1.f);

        /// Shows text, where "#{Context:Key}" is replaced with the localised string.
        MyGUI::TextBox* addText(MyGUI::Widget* parent, int x, int y, int w, int h, std::string_view caption,
            int fontHeight, const MyGUI::Colour& colour,
            MyGUI::Align align = MyGUI::Align::Left | MyGUI::Align::VCenter);
        /// Draws plain text, rather than a caption with tags, shortened to end in "..." when it is wider than w. See
        /// TextFit::shorten. A suffix, such as the size of a stack, comes after the text and is never shortened.
        MyGUI::TextBox* addFittedText(MyGUI::Widget* parent, int x, int y, int w, int h, std::string_view text,
            int fontHeight, const MyGUI::Colour& colour,
            MyGUI::Align align = MyGUI::Align::Left | MyGUI::Align::VCenter, std::string_view suffix = {});
        /// Draws plain text like addFittedText, but shortened before its last kept bytes, so they stay whole. See
        /// TextFit::shortenKeepingEnd.
        MyGUI::TextBox* addFittedTextKeepingEnd(MyGUI::Widget* parent, int x, int y, int w, int h,
            std::string_view text, std::size_t kept, int fontHeight, const MyGUI::Colour& colour);

        /// Shows the controller's icon for a button.
        void addGlyph(MyGUI::Widget* parent, int x, int y, int size, SDL_GameControllerButton button);
        /// Draws the glyph of a trigger, L2 or R2.
        void addGlyph(MyGUI::Widget* parent, int x, int y, int size, SDL_GameControllerAxis trigger);

        /// Shows an item's icon on a dark square.
        void addIcon(MyGUI::Widget* parent, int x, int y, int size, const MWWorld::Ptr& ptr, bool equipped);

        /// Shows an image, such as a magic effect's icon, on a dark square.
        void addImage(MyGUI::Widget* parent, int x, int y, int size, const std::string& texture);

        /// The big icon of a magic effect, such as for a spell's effects.
        std::string effectIcon(const ESM::MagicEffect& effect);

        /// Draws each effect in full with its icon, such as "Fortify Strength 5 to 20 pts for 30 secs on Self", in a
        /// column w wide. An effect's text wraps onto at most three lines. Stops before an effect that would go below
        /// bottom. Returns where the space below the last effect drawn starts.
        int drawEffectList(MyGUI::Widget* parent, int x, int y, int w, int bottom, const ESM::EffectList& effects);
        /// How tall drawEffectList draws the effects in a column w wide, when there is room for all of them.
        int effectListHeight(MyGUI::Widget* parent, int w, const ESM::EffectList& effects);

        /// Splits text into lines that fit the width, at most maxLines of them. The last line holds whatever is left.
        /// The text is measured in a hidden text box on the parent.
        std::vector<std::string> wrapText(
            MyGUI::Widget* parent, const std::string& text, int width, int fontHeight, std::size_t maxLines = 2);

        /// A button hint: an SDL controller button, and what it does.
        using Hint = std::pair<SDL_GameControllerButton, std::string>;

        /// Draws button hints in rows along the bottom of an area, starting another row above when one is full.
        /// Returns the top of the highest row, or the bottom when there are no hints. Clicking or tapping a hint
        /// presses its button. A finger can also be held on holdButton's hint, such as X's in the inventory, which
        /// places an item when held. onHold then follows the finger until it lifts, as a row's does, described at
        /// pointerHoldStart.
        int drawHints(MyGUI::Widget* parent, int x, int width, int bottom, const std::vector<Hint>& hints,
            SDL_GameControllerButton holdButton = SDL_CONTROLLER_BUTTON_INVALID,
            std::function<void(float x, float y, bool lifted)> onHold = nullptr);
        /// How tall drawHints would draw the hints in the width.
        int hintsHeight(MyGUI::Widget* parent, int width, const std::vector<Hint>& hints);

        /// Draws the screen's own tabs, switched with the shoulder buttons, and a status line at their right.
        /// Clicking a tab switches to it, as pressing a shoulder button that many times does.
        void drawTabRow(MyGUI::Widget* parent, int width, const std::vector<std::string>& captions, int selected,
            const std::string& status);

        /// Makes an area that the mouse can point at and click, such as a row of a list. Moving the mouse onto it
        /// calls onPoint, and a left click calls onClick. Either can be empty. They run at the start of the next
        /// frame, since they usually draw the panel again, which destroys the area's widget.
        void addPointerTarget(MyGUI::Widget* parent, int x, int y, int w, int h, std::function<void()> onPoint,
            std::function<void()> onClick, std::function<void(int steps)> onWheel = nullptr);

        /// A list row's pointer target, which also knows whether its row is selected. Touch has nothing to point with
        /// before it taps, so tapping a row that isn't selected only selects it, and tapping the selected row acts.
        /// With onSlideStart and onSlide, a finger can also slide sideways along the row. onSlideStart runs when the
        /// slide starts, and onSlide each time the finger moves, with how far it has moved since it went down, in
        /// millimetres, positive to the right. With onHold, a finger can also be held still on the row. onHold then
        /// follows the finger until it lifts, as described at pointerHoldStart.
        void addRowPointerTarget(MyGUI::Widget* parent, int x, int y, int w, int h, bool selected,
            std::function<void()> onPoint, std::function<void()> onClick, std::function<void(int steps)> onWheel,
            std::function<void()> onSlideStart = nullptr, std::function<void(float mm)> onSlide = nullptr,
            std::function<void(float x, float y, bool lifted)> onHold = nullptr);

        /// A slider's bar. Clicking or tapping it sets the slider to that point, and a finger can drag along it. onSet
        /// gets the point along the bar, from 0 at its left end to 1 at its right end.
        void addSliderPointerTarget(MyGUI::Widget* parent, int x, int y, int w, int h, std::function<void()> onPoint,
            std::function<void(float fraction)> onSet);
        /// Starts a finger's sideways drag on the slider bar or the row under it. A slider is set to that point.
        /// Returns false when there is neither there.
        bool pointerSlideStart(int x, int y);
        /// Sets the slider being dragged to where the finger is now. A finger past the bar's end sets the slider to
        /// that end. A row gets mm, how far the finger has moved sideways since it went down, in millimetres.
        void pointerSlide(int x, int y, float mm);
        void pointerSlideEnd();

        /// Starts following a finger held still on the row under it, at x and y in the layer's units. Returns false
        /// when there is no row there that takes a hold. The row's onHold gets where the finger is on the screen,
        /// from 0 to 1 with (0, 0) the top left corner, now and each time pointerHoldMove reports a move. It gets
        /// lifted set when pointerHoldEnd reports that the finger lifted.
        /// byMouse says that the mouse button is held rather than a finger.
        bool pointerHoldStart(int x, int y, float screenX, float screenY, bool byMouse = false);
        void pointerHoldMove(float screenX, float screenY);
        void pointerHoldEnd(float screenX, float screenY);
        /// Whether the hold that pointerHoldStart last started is the mouse's.
        bool pointerHoldByMouse();
        /// Whether the target under x and y, in the layer's units, takes a hold. A mouse press there waits to see
        /// whether it becomes a hold before it clicks.
        bool pointerTakesHold(int x, int y);

        /// Points at the target under the mouse, when it is a different one than before. The mouse manager calls it
        /// when the mouse moves in controller menus mode.
        void pointerMoved(int x, int y);
        /// Clicks the target under the mouse. Returns true when there was one, so the click goes no further.
        bool pointerClicked(int x, int y);
        /// Taps the target under a finger: a list row that isn't selected gets selected, and anything else is clicked.
        /// Returns true when there was a target.
        bool pointerTapped(int x, int y);
        /// Whether a pointer target, a list row, a hint or an area the wheel scrolls, is at a point.
        bool pointerTargetAt(int x, int y);
        /// Whether a point is on something a controller menu drew, rather than on the game beside it, such as above
        /// the dialogue panel. A dialog over the menus counts as covering everything.
        bool pointerOnPanel(int x, int y);

        /// Makes an area that the mouse wheel scrolls, such as a page of text. The wheel otherwise works as the
        /// d-pad's up and down. onWheel gets the wheel's steps, positive when it turns away from the player, and runs
        /// at the start of the next frame. onClickAt, when given, gets the point a click or a tap in the area was at,
        /// for text with links in it. The point is in the coordinates the area's widgets are placed in.
        /// Returns the area's widget.
        MyGUI::Widget* addWheelTarget(MyGUI::Widget* parent, int x, int y, int w, int h,
            std::function<void(int steps)> onWheel, std::function<void(MyGUI::IntPoint point)> onClickAt = {});
        /// Makes the mouse wheel over a widget call onWheel, as addWheelTarget does, while the widget keeps the
        /// mouse's clicks and drags, as the map needs.
        void addWheelOverlay(MyGUI::Widget* widget, std::function<void(int steps)> onWheel);
        /// Turns the wheel over the area under the mouse. Returns true when an area took it.
        bool pointerWheel(int x, int y, int steps);
        /// Notes where a finger that scrolls a list is now, without pointing at anything there. The list then gives the
        /// focus to the row under the finger, so the focus stays with what the finger drags.
        void fingerAt(int x, int y);
        /// Where the mouse is, as the menus last saw it move, for an area's onWheel. Before it has moved, where it was
        /// when the wheel last turned. A mouse move gives the same position that pointing at targets uses.
        MyGUI::IntPoint pointerPoint();
        /// How far the wheel scrolls text per step, in canvas units.
        inline constexpr float sWheelScrollStep = 90.f;

        /// Presses a controller button for the menu that shows, as clicking a button hint does.
        void pressButton(SDL_GameControllerButton button);

        /// Runs what the mouse asked for since the last frame. The window manager calls it every frame, before the
        /// windows update.
        void runPointerActions();
    }

    /// A list for a controller screen that scrolls to keep its focused row in view. Its rows are group headers and
    /// items, and only items take the focus. The screen draws each row, and the list keeps the focus and the scrolling
    /// for it. It also moves the focus with the held d-pad or left stick, and with the mouse: pointing at an item
    /// focuses it, and clicking an item focuses it and activates it, as A does.
    class ControllerList
    {
    public:
        using Row = ListScroll::Row;

        /// The focused item, counting items only.
        int getFocus() const { return mFocus; }
        void setFocus(int item) { mFocus = item; }
        /// Focuses the first item and scrolls to the top.
        void reset();

        /// The first row drawn. Setting it puts a row at the top, such as a group's header, as long as the focused
        /// item stays in view.
        int getScroll() const { return mScroll; }
        void setScroll(int row) { mScroll = row; }

        /// Moves the focus with the held d-pad or left stick, within itemCount items. Returns true when it moved, so
        /// the screen draws again.
        bool updateHeld(float duration, int itemCount);
        /// Forgets a held direction, as when the screen stops being the active one.
        void resetHeld() { mHeld.reset(); }

        /// Draws the rows that fit in an area, keeping the focused item in view, and never scrolling so far that space
        /// is left empty below the last row. drawRow draws a row at a height,
        /// and says whether the row is the focused item. Returns false when there are no items to draw, so the screen
        /// can show a message instead. Pointing at an item calls onChange after focusing it. Clicking one does the
        /// same, then calls onActivate. The mouse wheel scrolls the list and focuses the item under the mouse, then
        /// calls onChange. Without onChange, the wheel works as the d-pad instead. With onSlide, a finger sliding
        /// sideways along an item focuses it, calls onChange, and calls onSlide with started set and mm at 0. Each
        /// time the finger moves, onSlide gets how far it has moved since it went down, in millimetres, positive to
        /// the right. With onHold, a finger held still on an item focuses it, calls onChange, and calls onHold with
        /// where the finger is on the screen, from 0 to 1. onHold is called again each time the finger moves, and
        /// once more with lifted set when the finger lifts.
        bool draw(MyGUI::Widget* parent, int x, int y, int w, int h, const std::vector<Row>& rows,
            const std::function<void(std::size_t row, int y, bool focused)>& drawRow, std::function<void()> onChange,
            std::function<void()> onActivate, std::function<void(float mm, bool started)> onSlide = nullptr,
            std::function<void(float x, float y, bool lifted)> onHold = nullptr);

    private:
        int mFocus = 0;
        int mScroll = 0;
        HeldDirection mHeld;
    };
}

#endif
