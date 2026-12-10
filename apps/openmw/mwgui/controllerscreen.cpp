#include "controllerscreen.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <MyGUI_Gui.h>
#include <MyGUI_ILayer.h>
#include <MyGUI_ImageBox.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_LanguageManager.h>
#include <MyGUI_LayerManager.h>
#include <MyGUI_TextIterator.h>

#include <components/esm3/loadmgef.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/windowmanager.hpp"

#include "../mwworld/esmstore.hpp"
#include "../mwworld/ptr.hpp"

#include "itemwidget.hpp"
#include "textfit.hpp"
#include "textpacking.hpp"
#include "widgets.hpp"

namespace MWGui
{
    namespace
    {
        // What the mouse asked for since the last frame, run at the start of the next one.
        std::vector<std::function<void()>> sPointerActions;
        // The target the mouse last pointed at.
        MyGUI::Widget* sPointedAt = nullptr;
        // Where the mouse last moved to, and where it was when the wheel last turned.
        std::optional<MyGUI::IntPoint> sMovedTo;
        MyGUI::IntPoint sWheelPoint;

        // What a pointer target does, kept in its widget's user data.
        struct PointerTarget
        {
            std::function<void()> mOnPoint;
            std::function<void()> mOnClick;
            std::function<void(int)> mOnWheel;
            // A list row that isn't selected, which a tap selects rather than clicks.
            bool mTapSelects = false;
            // A slider's bar, which a click sets to the point clicked, from 0 at its left end to 1 at its right end.
            std::function<void(float)> mOnSlide;
            // A list row that a finger can slide sideways along. The second gets how far the finger has moved since it
            // went down, in millimetres.
            std::function<void()> mOnRowSlideStart;
            std::function<void(float)> mOnRowSlide;
            // A list row that a finger can be held still on. It follows the finger until it lifts.
            std::function<void(float, float, bool)> mOnRowHold;
            // An area whose clicks and taps need the point they were at, such as text with links in it.
            std::function<void(MyGUI::IntPoint)> mOnClickAt;
        };

        // A slider bar or a list row that a finger is dragging along. The bar's widget is drawn again as the slider
        // changes, so its place is kept here rather than the widget.
        struct Slide
        {
            std::function<void(float)> mOnSlide;
            MyGUI::ILayer* mLayer = nullptr;
            int mLeft = 0;
            int mWidth = 0;
            std::function<void(float)> mOnRowSlide;
        };
        std::optional<Slide> sSlide;

        // The row a finger or the mouse button is held on, which follows the finger or the pointer.
        std::function<void(float, float, bool)> sHold;
        bool sHoldByMouse = false;

        // Where a point in screen pixels is along a slider's bar, from 0 at its left end to 1 at its right end. The
        // bar's layer can be scaled, so the layer converts the point to the units the bar is drawn in first.
        float slideFraction(const Slide& slide, int x, int y)
        {
            const int left = slide.mLayer != nullptr ? slide.mLayer->getPosition(x, y).left : x;
            if (slide.mWidth <= 0)
                return 0.f;
            return std::clamp(static_cast<float>(left - slide.mLeft) / slide.mWidth, 0.f, 1.f);
        }

        Slide slideFor(const PointerTarget& target, MyGUI::Widget* widget)
        {
            MyGUI::Widget* root = widget;
            while (root->getParent() != nullptr)
                root = root->getParent();
            return Slide{ target.mOnSlide, root->getLayer(), widget->getAbsoluteLeft(), widget->getWidth() };
        }

        void queueSlide(const Slide& slide, int x, int y)
        {
            sPointerActions.emplace_back(
                [onSlide = slide.mOnSlide, fraction = slideFraction(slide, x, y)] { onSlide(fraction); });
        }

        // Clicks an area at a point in screen units. The area's layer can be scaled, so the layer converts the point
        // to the units the area's widgets are placed in first.
        void queueClickAt(const PointerTarget& target, MyGUI::Widget* widget, int x, int y)
        {
            MyGUI::Widget* root = widget;
            while (root->getParent() != nullptr)
                root = root->getParent();
            const MyGUI::ILayer* layer = root->getLayer();
            const MyGUI::IntPoint point = layer != nullptr ? layer->getPosition(x, y) : MyGUI::IntPoint(x, y);
            sPointerActions.emplace_back([onClickAt = target.mOnClickAt, point] { onClickAt(point); });
        }

        // The pointer target at a point. The targets are found here rather than through MyGUI's mouse focus, because
        // MyGUI keeps the mouse within a modal window, and the controller menus draw a modal window's panel apart
        // from the window.
        const PointerTarget* findPointerTarget(int x, int y, MyGUI::Widget*& widget)
        {
            widget = MyGUI::LayerManager::getInstance().getWidgetFromPoint(x, y);
            for (; widget != nullptr; widget = widget->getParent())
            {
                if (const PointerTarget* target = widget->getUserData<PointerTarget>(false))
                    return target;
                if (widget->getNeedMouseFocus())
                    return nullptr;
            }
            return nullptr;
        }

        // A target the wheel scrolls at a point, inside a widget, whatever else is over it there, such as a link on a
        // page the wheel scrolls.
        const PointerTarget* findWheelTarget(MyGUI::Widget* widget, const MyGUI::IntPoint& point)
        {
            for (std::size_t i = 0; i < widget->getChildCount(); ++i)
            {
                MyGUI::Widget* child = widget->getChildAt(i);
                if (!child->getVisible())
                    continue;
                if (const PointerTarget* found = findWheelTarget(child, point))
                    return found;
                const PointerTarget* target = child->getUserData<PointerTarget>(false);
                if (target != nullptr && target->mOnWheel && child->getAbsoluteCoord().inside(point))
                    return target;
            }
            return nullptr;
        }

        // Whether a widget, or one inside it, draws something at a point in its layer's coordinates. The panels group
        // what they draw in plain widgets that can cover the whole layer, so those only count by what is inside them.
        bool drawsAt(const MyGUI::Widget* widget, const MyGUI::IntPoint& point)
        {
            for (std::size_t i = 0; i < widget->getChildCount(); ++i)
            {
                const MyGUI::Widget* child = widget->getChildAt(i);
                if (!child->getVisible())
                    continue;
                if (child->getTypeName() == MyGUI::Widget::getClassTypeName())
                {
                    if (drawsAt(child, point))
                        return true;
                }
                else if (child->getAbsoluteCoord().inside(point))
                    return true;
            }
            return false;
        }

        // A panel on the layer of modal panels keeps the mouse from the screens under it, as its window would. It
        // gets a target with no actions, under its own, that covers the screen.
        void blockPointerUnder(MyGUI::Widget* parent)
        {
            MyGUI::Widget* root = parent;
            while (root->getParent() != nullptr)
                root = root->getParent();
            if (root->getLayer() == nullptr || root->getLayer()->getName() != "ControllerModal")
                return;
            constexpr std::string_view blockerName = "PointerBlocker";
            for (std::size_t i = 0; i < root->getChildCount(); ++i)
                if (root->getChildAt(i)->getName() == blockerName)
                    return;
            MyGUI::Widget* blocker = root->createWidget<MyGUI::Widget>("",
                MyGUI::IntCoord(MyGUI::IntPoint(), root->getSize()), MyGUI::Align::Default, std::string(blockerName));
            blocker->setUserData(PointerTarget{});
        }

        // Lets the mouse reach the widgets a parent holds, up to the first widget that takes the mouse itself. The
        // panels' roots and containers ignore the mouse, and by default that hides their children from it too.
        void passPointerThrough(MyGUI::Widget* widget)
        {
            for (; widget != nullptr && !widget->getNeedMouseFocus(); widget = widget->getParent())
                widget->setInheritsPick(true);
        }

        constexpr float sRepeatDelay = 0.35f;
        constexpr float sRepeatInterval = 0.08f;
        constexpr float sStickThreshold = 0.5f;
    }

    ControllerScreen::ControllerScreen()
        : WindowBase("openmw_controller_screen.layout")
    {
        mDisableGamepadCursor = true;
    }

    void ControllerScreen::onResChange(int /*width*/, int /*height*/)
    {
        // The layer scales its contents, so the screen fills the layer's own size rather than the screen's.
        mMainWidget->setCoord(MyGUI::IntCoord(MyGUI::IntPoint(), mMainWidget->getLayer()->getSize()));
        if (isVisible())
            redraw();
    }

    void ControllerScreen::setActiveControllerWindow(bool active)
    {
        // Other tabs hide this screen by moving it out of view, because the window manager only cycles through
        // visible windows.
        const MyGUI::IntSize size = mMainWidget->getLayer()->getSize();
        mMainWidget->setCoord(0, active ? 0 : size.height + 1, size.width, size.height);
        WindowBase::setActiveControllerWindow(active);
        if (active)
            redraw();
    }

    MyGUI::Widget* ControllerScreen::clearContent(bool background)
    {
        if (mContent != nullptr)
            MyGUI::Gui::getInstance().destroyWidget(mContent);
        const MyGUI::IntSize size = mMainWidget->getSize();
        mContent = mMainWidget->createWidget<MyGUI::Widget>(
            "", MyGUI::IntCoord(0, 0, size.width, size.height), MyGUI::Align::Stretch);
        mContent->setNeedMouseFocus(false);
        if (background)
            ControllerUi::addRect(mContent, 0, ControllerUi::sTabBarHeight, size.width,
                size.height - ControllerUi::sTabBarHeight, MyGUI::Colour::Black, 0.97f);
        return mContent;
    }

    bool HeldDirection::update(float duration, int& dx, int& dy)
    {
        const MWBase::InputManager* input = MWBase::Environment::get().getInputManager();
        const float stickX = input->getControllerAxisValue(SDL_CONTROLLER_AXIS_LEFTX);
        const float stickY = input->getControllerAxisValue(SDL_CONTROLLER_AXIS_LEFTY);
        dx = 0;
        dy = 0;
        if (input->isControllerButtonPressed(SDL_CONTROLLER_BUTTON_DPAD_LEFT) || stickX < -sStickThreshold)
            dx = -1;
        else if (input->isControllerButtonPressed(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || stickX > sStickThreshold)
            dx = 1;
        if (input->isControllerButtonPressed(SDL_CONTROLLER_BUTTON_DPAD_UP) || stickY < -sStickThreshold)
            dy = -1;
        else if (input->isControllerButtonPressed(SDL_CONTROLLER_BUTTON_DPAD_DOWN) || stickY > sStickThreshold)
            dy = 1;

        if (dx != mX || dy != mY)
        {
            mX = dx;
            mY = dy;
            mRepeatTimer = sRepeatDelay;
            return dx != 0 || dy != 0;
        }
        if (dx == 0 && dy == 0)
            return false;
        mRepeatTimer -= duration;
        if (mRepeatTimer > 0)
            return false;
        mRepeatTimer = sRepeatInterval;
        return true;
    }

    void HeldDirection::reset()
    {
        mX = 0;
        mY = 0;
    }

    namespace ControllerUi
    {
        void hideWindow(MyGUI::Widget* mainWidget)
        {
            mainWidget->setAlpha(0.f);
            if (MyGUI::Widget* client = mainWidget->getClientWidget())
                client->setVisible(false);
        }

        MyGUI::Widget* createPanelRoot(const std::string& layer)
        {
            if (!Settings::gui().mControllerMenus)
                return nullptr;
            MyGUI::ILayer* found = MyGUI::LayerManager::getInstance().getByName(layer, false);
            if (found == nullptr)
                return nullptr;
            MyGUI::Widget* root = MyGUI::Gui::getInstance().createWidget<MyGUI::Widget>(
                "", MyGUI::IntCoord(MyGUI::IntPoint(), found->getSize()), MyGUI::Align::Default, layer);
            root->setNeedMouseFocus(false);
            root->setVisible(false);
            return root;
        }

        void clearPanel(MyGUI::Widget* root)
        {
            root->setSize(root->getLayer()->getSize());
            while (root->getChildCount() > 0)
                MyGUI::Gui::getInstance().destroyWidget(root->getChildAt(0));
        }

        void drawProgressPanel(
            MyGUI::Widget* root, const std::string& label, float fraction, ProgressPlacement placement)
        {
            clearPanel(root);
            const MyGUI::IntSize size = root->getSize();
            const bool corner = placement == ProgressPlacement::BottomRight;
            const int h = corner ? 68 : 96;
            const int padding = corner ? 18 : 24;
            const int barHeight = corner ? 6 : 10;
            MyGUI::TextBox* text = addText(root, 0, 0, size.width, 30, label, sFontNormal, sBrightColour);
            const int w
                = std::clamp(text->getTextSize().width + 2 * padding, corner ? 260 : 420, size.width - 2 * sMargin);
            MyGUI::Gui::getInstance().destroyWidget(text);
            int x = (size.width - w) / 2;
            int y = (size.height - h) / 2;
            if (placement != ProgressPlacement::Middle)
                y = size.height - h - sMargin;
            if (corner)
                x = size.width - w - sMargin;
            addRect(root, x, y, w, h, MyGUI::Colour::parse("#0d0b08"));
            addRect(root, x, y, w, 1, sAccentColour, 0.6f);
            addText(root, x + padding, y + (corner ? 8 : 14), w - 2 * padding, 30, label, sFontNormal, sBrightColour);
            const int barY = y + h - padding - barHeight + (corner ? 4 : 0);
            addRect(root, x + padding, barY, w - 2 * padding, barHeight, MyGUI::Colour::Black, 0.6f);
            const int filled = static_cast<int>((w - 2 * padding) * std::clamp(fraction, 0.f, 1.f));
            if (filled > 0)
                addRect(root, x + padding, barY, filled, barHeight, sAccentColour);
        }

        std::string escaped(std::string_view text)
        {
            return MyGUI::TextIterator::toTagsString(MyGUI::UString(std::string(text))).asUTF8();
        }

        std::string localised(const std::string& text)
        {
            return MyGUI::LanguageManager::getInstance().replaceTags(MyGUI::UString(text)).asUTF8();
        }

        std::string plainText(const std::string& caption)
        {
            return MyGUI::TextIterator::getOnlyText(MyGUI::UString(localised(caption))).asUTF8();
        }

        std::string formatNumber(float value)
        {
            if (std::abs(value - std::round(value)) < 0.005f)
                return std::to_string(static_cast<int>(std::round(value)));
            std::ostringstream stream;
            stream << std::fixed << std::setprecision(2) << value;
            std::string text = stream.str();
            while (!text.empty() && text.back() == '0')
                text.pop_back();
            if (!text.empty() && text.back() == '.')
                text.pop_back();
            return text;
        }

        MyGUI::ImageBox* addRect(
            MyGUI::Widget* parent, int x, int y, int w, int h, const MyGUI::Colour& colour, float alpha)
        {
            auto* box = parent->createWidget<MyGUI::ImageBox>(
                "ImageBox", MyGUI::IntCoord(x, y, w, h), MyGUI::Align::Default);
            box->setImageTexture("white");
            box->setColour(colour);
            box->setAlpha(alpha);
            box->setNeedMouseFocus(false);
            return box;
        }

        MyGUI::TextBox* addText(MyGUI::Widget* parent, int x, int y, int w, int h, std::string_view caption,
            int fontHeight, const MyGUI::Colour& colour, MyGUI::Align align)
        {
            auto* text = parent->createWidget<MyGUI::TextBox>(
                "NormalText", MyGUI::IntCoord(x, y, w, h), MyGUI::Align::Default);
            text->setFontHeight(fontHeight);
            text->setTextColour(colour);
            text->setTextAlign(align);
            text->setTextShadow(true);
            text->setTextShadowColour(MyGUI::Colour::Black);
            text->setCaptionWithReplacing(std::string(caption));
            text->setNeedMouseFocus(false);
            return text;
        }

        MyGUI::TextBox* addFittedText(MyGUI::Widget* parent, int x, int y, int w, int h, std::string_view text,
            int fontHeight, const MyGUI::Colour& colour, MyGUI::Align align, std::string_view suffix)
        {
            MyGUI::TextBox* box = addText(parent, x, y, w, h, {}, fontHeight, colour, align);
            const auto measure = [&](std::string_view candidate) {
                box->setCaption(MyGUI::UString(escaped(std::string(candidate) + std::string(suffix))));
                return box->getTextSize().width;
            };
            box->setCaption(MyGUI::UString(escaped(TextFit::shorten(text, w, measure) + std::string(suffix))));
            return box;
        }

        MyGUI::TextBox* addFittedTextKeepingEnd(MyGUI::Widget* parent, int x, int y, int w, int h,
            std::string_view text, std::size_t kept, int fontHeight, const MyGUI::Colour& colour)
        {
            MyGUI::TextBox* box = addText(parent, x, y, w, h, {}, fontHeight, colour);
            const auto measure = [&](std::string_view candidate) {
                box->setCaption(MyGUI::UString(escaped(std::string(candidate))));
                return box->getTextSize().width;
            };
            box->setCaption(MyGUI::UString(escaped(TextFit::shortenKeepingEnd(text, kept, w, measure))));
            return box;
        }

        namespace
        {
            void addGlyphImage(MyGUI::Widget* parent, int x, int y, int size, const std::string& texture)
            {
                auto* image = parent->createWidget<MyGUI::ImageBox>(
                    "ImageBox", MyGUI::IntCoord(x, y, size, size), MyGUI::Align::Default);
                image->setImageTexture(texture);
                image->setColour(MyGUI::Colour::parse("#ccb589"));
                image->setAlpha(0.85f);
                image->setNeedMouseFocus(false);
            }
        }

        void addGlyph(MyGUI::Widget* parent, int x, int y, int size, SDL_GameControllerButton button)
        {
            addGlyphImage(
                parent, x, y, size, MWBase::Environment::get().getInputManager()->getControllerButtonIcon(button));
        }

        void addGlyph(MyGUI::Widget* parent, int x, int y, int size, SDL_GameControllerAxis trigger)
        {
            addGlyphImage(
                parent, x, y, size, MWBase::Environment::get().getInputManager()->getControllerAxisIcon(trigger));
        }

        void addIcon(MyGUI::Widget* parent, int x, int y, int size, const MWWorld::Ptr& ptr, bool equipped)
        {
            addRect(parent, x, y, size, size, sIconBackColour, 0.9f);
            auto* icon = parent->createWidget<ItemWidget>(
                "MW_ItemIcon", MyGUI::IntCoord(x, y, size, size), MyGUI::Align::Default);
            icon->setItem(ptr, equipped ? ItemWidget::Equip : ItemWidget::None);
            icon->setNeedMouseFocus(false);
        }

        void addImage(MyGUI::Widget* parent, int x, int y, int size, const std::string& texture)
        {
            addRect(parent, x, y, size, size, sIconBackColour, 0.9f);
            const VFS::Manager& vfs = *MWBase::Environment::get().getResourceSystem()->getVFS();
            auto* image = parent->createWidget<MyGUI::ImageBox>(
                "ImageBox", MyGUI::IntCoord(x + 2, y + 2, size - 4, size - 4), MyGUI::Align::Default);
            image->setImageTexture(Misc::ResourceHelpers::correctIconPath(VFS::Path::toNormalized(texture), vfs));
            image->setNeedMouseFocus(false);
        }

        std::string effectIcon(const ESM::MagicEffect& effect)
        {
            return std::string(Misc::ResourceHelpers::correctBigIconPath(
                effect.mIcon.getNormalized(), *MWBase::Environment::get().getResourceSystem()->getVFS())
                    .value());
        }

        std::vector<std::string> effectLines(MyGUI::Widget* parent, int w, const Widgets::SpellEffectParams& params)
        {
            return wrapText(parent, localised(Widgets::describeSpellEffect(params)), w - 36, sFontNormal, 3);
        }

        int effectListHeight(MyGUI::Widget* parent, int w, const ESM::EffectList& effects)
        {
            int height = 0;
            for (const Widgets::SpellEffectParams& params : Widgets::MWEffectList::effectListFromESM(&effects))
                height += std::max(static_cast<int>(effectLines(parent, w, params).size()) * 24, 28) + 6;
            return height;
        }

        int drawEffectList(MyGUI::Widget* parent, int x, int y, int w, int bottom, const ESM::EffectList& effects)
        {
            const MWWorld::Store<ESM::MagicEffect>& magicEffects
                = MWBase::Environment::get().getESMStore()->get<ESM::MagicEffect>();
            int ry = y;
            for (const Widgets::SpellEffectParams& params : Widgets::MWEffectList::effectListFromESM(&effects))
            {
                const std::vector<std::string> lines = effectLines(parent, w, params);
                const int effectH = static_cast<int>(lines.size()) * 24;
                if (ry + effectH > bottom)
                    break;
                addImage(parent, x, ry, 26, effectIcon(*magicEffects.find(params.mEffectID)));
                for (std::size_t line = 0; line < lines.size(); ++line)
                    addText(parent, x + 36, ry + static_cast<int>(line) * 24, w - 36, 24, escaped(lines[line]),
                        sFontNormal, sNewColour);
                ry += std::max(effectH, 28) + 6;
            }
            return ry;
        }

        std::vector<std::string> wrapText(
            MyGUI::Widget* parent, const std::string& text, int width, int fontHeight, std::size_t maxLines)
        {
            MyGUI::TextBox* probe = addText(parent, 0, 0, width, fontHeight * 2, {}, fontHeight, sTextColour);
            probe->setVisible(false);
            std::vector<std::string> lines(1);
            std::istringstream words(text);
            std::string word;
            while (words >> word)
            {
                std::string& line = lines.back();
                const std::string longer = line.empty() ? word : line + " " + word;
                probe->setCaption(MyGUI::UString(longer));
                if (!line.empty() && probe->getTextSize().width > width && lines.size() < maxLines)
                    lines.emplace_back(word);
                else
                    line = longer;
            }
            MyGUI::Gui::getInstance().destroyWidget(probe);
            return lines;
        }

        constexpr int sHintGlyphSize = 26;
        constexpr int sHintLabelX = sHintGlyphSize + 8;
        constexpr int sHintGap = 24;
        constexpr int sHintRowHeight = 40;

        // Each hint's index and width, in the rows they break into to fit the width. The labels are measured in a
        // hidden text box.
        std::vector<std::vector<std::pair<std::size_t, int>>> layoutHints(
            MyGUI::Widget* parent, int width, const std::vector<Hint>& hints)
        {
            MyGUI::TextBox* probe = addText(parent, 0, 0, width, 34, {}, sFontNormal, sBrightColour);
            probe->setVisible(false);
            std::vector<int> widths;
            for (const Hint& hint : hints)
            {
                probe->setCaptionWithReplacing(hint.second);
                widths.push_back(sHintLabelX + probe->getTextSize().width);
            }
            MyGUI::Gui::getInstance().destroyWidget(probe);
            std::vector<std::vector<std::pair<std::size_t, int>>> rows;
            for (const std::vector<std::size_t>& row : packRows(widths, sHintGap, width))
            {
                rows.emplace_back();
                for (std::size_t i : row)
                    rows.back().emplace_back(i, widths[i]);
            }
            return rows;
        }

        int hintsHeight(MyGUI::Widget* parent, int width, const std::vector<Hint>& hints)
        {
            if (hints.empty())
                return 0;
            return sHintRowHeight * static_cast<int>(layoutHints(parent, width, hints).size());
        }

        int drawHints(MyGUI::Widget* parent, int x, int width, int bottom, const std::vector<Hint>& hints,
            SDL_GameControllerButton holdButton, std::function<void(float x, float y, bool lifted)> onHold)
        {
            if (hints.empty())
                return bottom;
            const std::vector<std::vector<std::pair<std::size_t, int>>> rows = layoutHints(parent, width, hints);
            const int top = bottom - sHintRowHeight * static_cast<int>(rows.size());
            for (std::size_t row = 0; row < rows.size(); ++row)
            {
                const int y = top + static_cast<int>(row) * sHintRowHeight;
                int hx = x;
                for (const auto& [index, hintWidth] : rows[row])
                {
                    const auto& [button, caption] = hints[index];
                    addGlyph(parent, hx, y, sHintGlyphSize, button);
                    addText(parent, hx + sHintLabelX, y - 4, hintWidth - sHintLabelX + 8, 34, caption, sFontNormal,
                        sBrightColour);
                    // Clicking a hint presses its button. The d-pad's hints stand for two directions, so they don't.
                    if (button != SDL_CONTROLLER_BUTTON_DPAD_UP && button != SDL_CONTROLLER_BUTTON_DPAD_DOWN
                        && button != SDL_CONTROLLER_BUTTON_DPAD_LEFT && button != SDL_CONTROLLER_BUTTON_DPAD_RIGHT)
                    {
                        const SDL_GameControllerButton pressed = button;
                        if (button == holdButton && onHold)
                            addRowPointerTarget(
                                parent, hx, y - 4, hintWidth, 34, true, nullptr, [pressed] { pressButton(pressed); },
                                nullptr, nullptr, nullptr, onHold);
                        else
                            addPointerTarget(
                                parent, hx, y - 4, hintWidth, 34, nullptr, [pressed] { pressButton(pressed); });
                    }
                    hx += hintWidth + sHintGap;
                }
            }
            return top;
        }

        void drawTabRow(MyGUI::Widget* parent, int width, const std::vector<std::string>& captions, int selected,
            const std::string& status)
        {
            int x = sMargin;
            addGlyph(parent, x, 59, 22, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
            addPointerTarget(parent, x, 54, 30, 32, nullptr, [] { pressButton(SDL_CONTROLLER_BUTTON_LEFTSHOULDER); });
            x += 34;
            for (int tab = 0; tab < static_cast<int>(captions.size()); ++tab)
            {
                const bool isSelected = tab == selected;
                MyGUI::TextBox* label = addText(parent, x, 50, 200, 40, captions[tab], sFontNormal,
                    isSelected ? sBrightColour : sDimColour, MyGUI::Align::Left | MyGUI::Align::VCenter);
                const int labelW = label->getTextSize().width + 24;
                label->setCoord(x, 50, labelW, 40);
                label->setTextAlign(MyGUI::Align::Center);
                if (isSelected)
                    addRect(parent, x + 8, 84, labelW - 16, 2, sAccentColour);
                // The shoulder buttons step through the tabs, so clicking a tab steps to it.
                const int steps = tab - selected;
                if (steps != 0)
                    addPointerTarget(parent, x, 50, labelW, 40, nullptr, [steps] {
                        for (int i = 0; i < std::abs(steps); ++i)
                            pressButton(
                                steps > 0 ? SDL_CONTROLLER_BUTTON_RIGHTSHOULDER : SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
                    });
                x += labelW + 6;
            }
            addGlyph(parent, x + 4, 59, 22, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
            addPointerTarget(
                parent, x + 4, 54, 30, 32, nullptr, [] { pressButton(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER); });

            // The status sits at the right of the row. When it would run into the tabs, as on a 4:3 screen, its parts,
            // which wide gaps keep apart, go on as many lines as it takes.
            const int statusLeft = x + 4 + 22 + 24;
            const int room = std::max(1, width - sMargin - statusLeft);
            MyGUI::TextBox* probe = addText(parent, 0, 0, room, 40, status, sFontSmall, sDimColour);
            probe->setVisible(false);
            const std::vector<std::string> lines = packStatus(status, room, [&](const std::string& text) {
                probe->setCaptionWithReplacing(text);
                return probe->getTextSize().width;
            });
            const int count = static_cast<int>(lines.size());
            const int bandTop = count <= 2 ? 50 : 46;
            const int lineHeight = (count <= 2 ? 40 : 46) / count;
            for (int i = 0; i < count; ++i)
            {
                // A part too wide for the room on its own reaches left into the gap, rather than being cut off.
                probe->setCaptionWithReplacing(lines[i]);
                const int left = std::min(statusLeft, width - sMargin - probe->getTextSize().width);
                addText(parent, left, bandTop + i * lineHeight, width - sMargin - left, lineHeight, lines[i],
                    sFontSmall, sDimColour, MyGUI::Align::Right | MyGUI::Align::VCenter);
            }
            MyGUI::Gui::getInstance().destroyWidget(probe);
            addRect(parent, 0, 94, width, 1, sAccentColour, 0.2f);
        }

        void addPointerTarget(MyGUI::Widget* parent, int x, int y, int w, int h, std::function<void()> onPoint,
            std::function<void()> onClick, std::function<void(int steps)> onWheel)
        {
            passPointerThrough(parent);
            blockPointerUnder(parent);
            MyGUI::Widget* area
                = parent->createWidget<MyGUI::Widget>("", MyGUI::IntCoord(x, y, w, h), MyGUI::Align::Default);
            area->setNeedMouseFocus(true);
            area->setUserData(PointerTarget{ std::move(onPoint), std::move(onClick), std::move(onWheel) });
        }

        void addRowPointerTarget(MyGUI::Widget* parent, int x, int y, int w, int h, bool selected,
            std::function<void()> onPoint, std::function<void()> onClick, std::function<void(int steps)> onWheel,
            std::function<void()> onSlideStart, std::function<void(float mm)> onSlide,
            std::function<void(float x, float y, bool lifted)> onHold)
        {
            passPointerThrough(parent);
            blockPointerUnder(parent);
            MyGUI::Widget* area
                = parent->createWidget<MyGUI::Widget>("", MyGUI::IntCoord(x, y, w, h), MyGUI::Align::Default);
            area->setNeedMouseFocus(true);
            area->setUserData(PointerTarget{ std::move(onPoint), std::move(onClick), std::move(onWheel), !selected,
                nullptr, std::move(onSlideStart), std::move(onSlide), std::move(onHold) });
        }

        void addSliderPointerTarget(MyGUI::Widget* parent, int x, int y, int w, int h, std::function<void()> onPoint,
            std::function<void(float fraction)> onSet)
        {
            passPointerThrough(parent);
            blockPointerUnder(parent);
            MyGUI::Widget* area
                = parent->createWidget<MyGUI::Widget>("", MyGUI::IntCoord(x, y, w, h), MyGUI::Align::Default);
            area->setNeedMouseFocus(true);
            area->setUserData(PointerTarget{ std::move(onPoint), nullptr, nullptr, false, std::move(onSet) });
        }

        bool pointerSlideStart(int x, int y)
        {
            sSlide.reset();
            MyGUI::Widget* widget = nullptr;
            const PointerTarget* target = findPointerTarget(x, y, widget);
            if (target != nullptr && target->mOnRowSlide)
            {
                if (target->mOnRowSlideStart)
                    sPointerActions.emplace_back(target->mOnRowSlideStart);
                sSlide = Slide{};
                sSlide->mOnRowSlide = target->mOnRowSlide;
                return true;
            }
            if (target == nullptr || !target->mOnSlide)
                return false;
            sSlide = slideFor(*target, widget);
            queueSlide(*sSlide, x, y);
            return true;
        }

        void pointerSlide(int x, int y, float mm)
        {
            if (!sSlide)
                return;
            if (sSlide->mOnRowSlide)
                sPointerActions.emplace_back([onSlide = sSlide->mOnRowSlide, mm] { onSlide(mm); });
            else
                queueSlide(*sSlide, x, y);
        }

        void pointerSlideEnd()
        {
            sSlide.reset();
        }

        bool pointerHoldStart(int x, int y, float screenX, float screenY, bool byMouse)
        {
            sHold = nullptr;
            MyGUI::Widget* widget = nullptr;
            const PointerTarget* target = findPointerTarget(x, y, widget);
            if (target == nullptr || !target->mOnRowHold)
                return false;
            sHold = target->mOnRowHold;
            sHoldByMouse = byMouse;
            pointerHoldMove(screenX, screenY);
            return true;
        }

        bool pointerHoldByMouse()
        {
            return sHoldByMouse;
        }

        bool pointerTakesHold(int x, int y)
        {
            MyGUI::Widget* widget = nullptr;
            const PointerTarget* target = findPointerTarget(x, y, widget);
            return target != nullptr && target->mOnRowHold;
        }

        void pointerHoldMove(float screenX, float screenY)
        {
            if (sHold)
                sPointerActions.emplace_back([onHold = sHold, screenX, screenY] { onHold(screenX, screenY, false); });
        }

        void pointerHoldEnd(float screenX, float screenY)
        {
            if (sHold)
                sPointerActions.emplace_back([onHold = sHold, screenX, screenY] { onHold(screenX, screenY, true); });
            sHold = nullptr;
        }

        void pointerMoved(int x, int y)
        {
            // Only a pointer that moves points at things, so a resting one doesn't fight the d-pad when the panel
            // draws again under it.
            sMovedTo = MyGUI::IntPoint(x, y);
            MyGUI::Widget* widget = nullptr;
            const PointerTarget* target = findPointerTarget(x, y, widget);
            if (widget == sPointedAt)
                return;
            sPointedAt = widget;
            if (target != nullptr && target->mOnPoint)
                sPointerActions.emplace_back(target->mOnPoint);
        }

        MyGUI::Widget* addWheelTarget(MyGUI::Widget* parent, int x, int y, int w, int h,
            std::function<void(int steps)> onWheel, std::function<void(MyGUI::IntPoint point)> onClickAt)
        {
            passPointerThrough(parent);
            blockPointerUnder(parent);
            MyGUI::Widget* area
                = parent->createWidget<MyGUI::Widget>("", MyGUI::IntCoord(x, y, w, h), MyGUI::Align::Default);
            area->setNeedMouseFocus(true);
            PointerTarget target{ nullptr, nullptr, std::move(onWheel) };
            target.mOnClickAt = std::move(onClickAt);
            area->setUserData(std::move(target));
            return area;
        }

        void addWheelOverlay(MyGUI::Widget* widget, std::function<void(int steps)> onWheel)
        {
            // The overlay doesn't take the mouse, so the pointer still finds the widget under it. Only the wheel looks
            // for the overlay, by where it is.
            MyGUI::Widget* overlay = widget->createWidget<MyGUI::Widget>(
                "", MyGUI::IntCoord(MyGUI::IntPoint(), widget->getSize()), MyGUI::Align::Stretch);
            overlay->setNeedMouseFocus(false);
            overlay->setUserData(PointerTarget{ nullptr, nullptr, std::move(onWheel) });
        }

        bool pointerWheel(int x, int y, int steps)
        {
            MyGUI::Widget* widget = nullptr;
            const PointerTarget* target = findPointerTarget(x, y, widget);
            if ((target == nullptr || !target->mOnWheel) && widget != nullptr)
            {
                // Something the wheel doesn't scroll, such as a link, can be on a page that it does. The point is in
                // screen units, and the layer converts it to the units its widgets are placed in.
                MyGUI::Widget* root = widget;
                while (root->getParent() != nullptr)
                    root = root->getParent();
                const MyGUI::ILayer* layer = root->getLayer();
                target = findWheelTarget(root, layer != nullptr ? layer->getPosition(x, y) : MyGUI::IntPoint(x, y));
            }
            if (target == nullptr || !target->mOnWheel)
                return false;
            sWheelPoint = MyGUI::IntPoint(x, y);
            sPointerActions.emplace_back([onWheel = target->mOnWheel, steps] { onWheel(steps); });
            return true;
        }

        void fingerAt(int x, int y)
        {
            sMovedTo = MyGUI::IntPoint(x, y);
        }

        MyGUI::IntPoint pointerPoint()
        {
            return sMovedTo.value_or(sWheelPoint);
        }

        bool pointerClicked(int x, int y)
        {
            MyGUI::Widget* widget = nullptr;
            const PointerTarget* target = findPointerTarget(x, y, widget);
            if (target == nullptr)
                return false;
            if (target->mOnClick)
                sPointerActions.emplace_back(target->mOnClick);
            if (target->mOnSlide)
                queueSlide(slideFor(*target, widget), x, y);
            if (target->mOnClickAt)
                queueClickAt(*target, widget, x, y);
            return true;
        }

        bool pointerTargetAt(int x, int y)
        {
            MyGUI::Widget* widget = nullptr;
            return findPointerTarget(x, y, widget) != nullptr;
        }

        bool pointerOnPanel(int x, int y)
        {
            MyGUI::EnumeratorWidgetPtr roots = MyGUI::Gui::getInstance().getEnumerator();
            while (roots.next())
            {
                const MyGUI::Widget* root = roots.current();
                const MyGUI::ILayer* layer = root->getLayer();
                if (layer == nullptr || !root->getVisible() || root->getChildCount() == 0)
                    continue;
                if (layer->getName() == "ControllerModal")
                    return true;
                if (layer->getName() != "ControllerMenus")
                    continue;
                if (drawsAt(root, layer->getPosition(x, y)))
                    return true;
            }
            return false;
        }

        bool pointerTapped(int x, int y)
        {
            MyGUI::Widget* widget = nullptr;
            const PointerTarget* target = findPointerTarget(x, y, widget);
            if (target == nullptr)
                return false;
            sMovedTo = MyGUI::IntPoint(x, y);
            sPointedAt = widget;
            const std::function<void()>& action = target->mTapSelects ? target->mOnPoint : target->mOnClick;
            if (action)
                sPointerActions.emplace_back(action);
            if (target->mOnSlide)
                queueSlide(slideFor(*target, widget), x, y);
            if (target->mOnClickAt)
                queueClickAt(*target, widget, x, y);
            return true;
        }

        void pressButton(SDL_GameControllerButton button)
        {
            MWBase::Environment::get().getInputManager()->pressControllerMenuButton(button);
        }

        void runPointerActions()
        {
            std::vector<std::function<void()>> actions;
            actions.swap(sPointerActions);
            for (const std::function<void()>& action : actions)
                action();
        }
    }

    void ControllerList::reset()
    {
        mFocus = 0;
        mScroll = 0;
    }

    bool ControllerList::updateHeld(float duration, int itemCount)
    {
        int dx = 0;
        int dy = 0;
        if (!mHeld.update(duration, dx, dy) || dy == 0 || itemCount <= 0)
            return false;
        const int focus = std::clamp(mFocus + dy, 0, itemCount - 1);
        if (focus == mFocus)
            return false;
        mFocus = focus;
        return true;
    }

    bool ControllerList::draw(MyGUI::Widget* parent, int x, int y, int w, int h, const std::vector<Row>& rows,
        const std::function<void(std::size_t row, int y, bool focused)>& drawRow, std::function<void()> onChange,
        std::function<void()> onActivate, std::function<void(float mm, bool started)> onSlide,
        std::function<void(float x, float y, bool lifted)> onHold)
    {
        const int itemCount = ListScroll::itemCount(rows);
        if (itemCount == 0)
            return false;
        mFocus = std::clamp(mFocus, 0, itemCount - 1);

        // Scroll so the focused row is in view. The list doesn't scroll past its end, which would leave empty space
        // below it, as when it gets shorter.
        mScroll = ListScroll::scrollToShow(rows, mScroll, ListScroll::rowOfItem(rows, mFocus), h);
        const int maxScroll = ListScroll::maxScroll(rows, h);
        mScroll = std::min(mScroll, maxScroll);

        // The wheel scrolls the list a row at a time, and the item under the mouse then takes the focus, so moving the
        // mouse afterwards doesn't pull the focus back. It goes behind the rows, so a header or the space below the
        // last row takes the wheel too.
        std::function<void(int)> onWheel;
        if (onChange)
        {
            // The mouse's position is in screen pixels, and the layer converts it to the units the rows are drawn in.
            MyGUI::Widget* root = parent;
            while (root->getParent() != nullptr)
                root = root->getParent();
            onWheel = [this, shared = std::make_shared<const std::vector<Row>>(rows), h, maxScroll, onChange,
                          layer = root->getLayer(), top = parent->getAbsoluteTop() + y](int steps) {
                const std::vector<Row>& all = *shared;
                const int scroll = std::clamp(mScroll - steps, 0, maxScroll);
                if (scroll == mScroll)
                    return;
                // A finger that scrolls the list can have moved past its edge, and the row at that edge is the one it
                // drags.
                const MyGUI::IntPoint point = ControllerUi::pointerPoint();
                const int pointY = std::clamp(
                    (layer != nullptr ? layer->getPosition(point.left, point.top).top : point.top) - top, 0, h - 1);
                const int focusRow = ListScroll::itemRowAt(all, scroll, h, pointY);
                if (focusRow < 0)
                    return;
                mScroll = scroll;
                mFocus = ListScroll::itemsBefore(all, focusRow);
                onChange();
            };
            ControllerUi::addWheelTarget(parent, x, y, w, h, onWheel);
        }

        int item = ListScroll::itemsBefore(rows, mScroll);
        int rowY = y;
        for (std::size_t i = static_cast<std::size_t>(mScroll); i < rows.size(); ++i)
        {
            const Row& row = rows[i];
            if (rowY + row.mHeight > y + h)
                break;
            drawRow(i, rowY, row.mItem && item == mFocus);
            if (row.mItem)
            {
                const int thisItem = item;
                std::function<void()> onSlideStart;
                std::function<void(float)> onRowSlide;
                if (onSlide)
                {
                    onSlideStart = [this, thisItem, onChange, onSlide] {
                        const bool changed = mFocus != thisItem;
                        mFocus = thisItem;
                        if (changed && onChange)
                            onChange();
                        onSlide(0.f, true);
                    };
                    onRowSlide = [onSlide](float mm) { onSlide(mm, false); };
                }
                std::function<void(float, float, bool)> onRowHold;
                if (onHold)
                {
                    onRowHold = [this, thisItem, onChange, onHold](float screenX, float screenY, bool lifted) {
                        if (mFocus != thisItem)
                        {
                            mFocus = thisItem;
                            if (onChange)
                                onChange();
                        }
                        onHold(screenX, screenY, lifted);
                    };
                }
                ControllerUi::addRowPointerTarget(
                    parent, x, rowY, w, row.mHeight, item == mFocus,
                    [this, thisItem, onChange] {
                        if (mFocus == thisItem)
                            return;
                        mFocus = thisItem;
                        if (onChange)
                            onChange();
                    },
                    [this, thisItem, onChange, onActivate] {
                        // The screen first catches up with the clicked item, so what A does acts on it.
                        const bool changed = mFocus != thisItem;
                        mFocus = thisItem;
                        if (changed && onChange)
                            onChange();
                        if (onActivate)
                            onActivate();
                    },
                    onWheel, onSlideStart, onRowSlide, onRowHold);
                ++item;
            }
            rowY += row.mHeight;
        }
        return true;
    }
}
