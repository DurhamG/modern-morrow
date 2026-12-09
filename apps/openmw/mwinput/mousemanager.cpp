#include "mousemanager.hpp"

#include <algorithm>

#include <MyGUI_Button.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_RenderManager.h>
#include <SDL_timer.h>

#include <components/lua_ui/input.hpp>
#include <components/sdlutil/sdlinputwrapper.hpp>
#include <components/sdlutil/sdlmappings.hpp>
#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/luamanager.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwgui/controllerscreen.hpp"
#include "../mwgui/settingswindow.hpp"
#include "../mwgui/windowbase.hpp"

#include "../mwworld/player.hpp"

#include "actions.hpp"
#include "bindingsmanager.hpp"
#include "menupointer.hpp"
#include "touchgestures.hpp"

namespace MWInput
{
    MouseManager::MouseManager(
        BindingsManager* bindingsManager, SDLUtil::InputWrapper* inputWrapper, SDL_Window* window)
        : mBindingsManager(bindingsManager)
        , mInputWrapper(inputWrapper)
        , mWindow(window)
        , mGuiCursorX(0)
        , mGuiCursorY(0)
        , mMouseWheel(0)
        , mMouseLookEnabled(false)
        , mGuiCursorEnabled(true)
        , mCursorMode(MWBase::CursorMode::Free)
        , mLastWarpX(-1)
        , mLastWarpY(-1)
        , mMouseMoveX(0)
        , mMouseMoveY(0)
    {
        int w, h;
        SDL_GetWindowSize(window, &w, &h);

        float uiScale = MWBase::Environment::get().getWindowManager()->getScalingFactor();
        mGuiCursorX = w / (2.f * uiScale);
        mGuiCursorY = h / (2.f * uiScale);
    }

    bool MouseManager::usesControllerMenus() const
    {
        if (!Settings::gui().mControllerMenus || mBindingsManager->isDetectingBindingState())
            return false;
        MWBase::WindowManager* winMgr = MWBase::Environment::get().getWindowManager();
        if (!winMgr->isGuiMode())
            return false;
        const MWGui::WindowBase* topWin = winMgr->getActiveControllerWindow();
        return topWin != nullptr && topWin->isVisible();
    }

    void MouseManager::mouseMoved(const SDLUtil::MouseMotionEvent& arg)
    {
        mBindingsManager->mouseMoved(arg);

        MWBase::InputManager* input = MWBase::Environment::get().getInputManager();
        input->setJoystickLastUsed(false);
        input->resetIdleTime();

        if (mGuiCursorEnabled)
        {
            input->setGamepadGuiCursorEnabled(true);

            // We keep track of our own mouse position, so that moving the mouse while in
            // game mode does not move the position of the GUI cursor
            MWBase::WindowManager* winMgr = MWBase::Environment::get().getWindowManager();
            float uiScale = winMgr->getScalingFactor();
            mGuiCursorX = static_cast<float>(arg.x) / uiScale;
            mGuiCursorY = static_cast<float>(arg.y) / uiScale;

            if (arg.zrel != 0)
                mMouseWheel = static_cast<int>(arg.z);

            MyGUI::InputManager::getInstance().injectMouseMove(
                static_cast<int>(mGuiCursorX), static_cast<int>(mGuiCursorY), mMouseWheel);

            winMgr->setCursorActive(true);

            // Check if this movement is from our recent mouse warp
            bool isFromWarp = (mLastWarpX >= 0 && mLastWarpY >= 0 && std::abs(mGuiCursorX - mLastWarpX) < 0.5f
                && std::abs(mGuiCursorY - mLastWarpY) < 0.5f);

            if (Settings::gui().mControllerMenus && !winMgr->getCursorVisible()
                && (std::abs(arg.xrel) > 1 || std::abs(arg.yrel) > 1) && !isFromWarp)
            {
                // Unhide the cursor if it was hidden to show a controller tooltip.
                winMgr->setControllerTooltipVisible(false);
                winMgr->setCursorVisible(true);
            }

            // In controller menus mode, a mouse that moves points at the menus' pointer targets.
            if (!isFromWarp && (arg.xrel != 0 || arg.yrel != 0) && usesControllerMenus())
            {
                menuMouseUsed();
                MWGui::ControllerUi::pointerMoved(static_cast<int>(mGuiCursorX), static_cast<int>(mGuiCursorY));
            }

            // A held press follows the pointer once it has become a hold.
            if (mHeldPress)
            {
                mHeldPress->mFarthest
                    = std::max(mHeldPress->mFarthest, (cursorInWindow() - mHeldPress->mStart).length());
                if (mHeldPress->mHolding)
                {
                    const osg::Vec2f onScreen = cursorOnScreen();
                    MWGui::ControllerUi::pointerHoldMove(onScreen.x(), onScreen.y());
                }
            }

            // Clear warp tracking after processing
            mLastWarpX = -1;
            mLastWarpY = -1;
        }

        if (mMouseLookEnabled && !input->controlsDisabled())
        {
            MWBase::World* world = MWBase::Environment::get().getWorld();

            const float cameraSensitivity = Settings::input().mCameraSensitivity;
            float x = arg.xrel * cameraSensitivity * (Settings::input().mInvertXAxis ? -1 : 1) / 256.f;
            float y = arg.yrel * cameraSensitivity * (Settings::input().mInvertYAxis ? -1 : 1)
                * Settings::input().mCameraYMultiplier / 256.f;

            float rot[3];
            rot[0] = -y;
            rot[1] = 0.0f;
            rot[2] = -x;

            // Only actually turn player when we're not in vanity mode
            if (!world->vanityRotateCamera(rot) && input->getControlSwitch("playerlooking"))
            {
                MWWorld::Player& player = world->getPlayer();
                player.yaw(x);
                player.pitch(y);
            }
            else if (!input->getControlSwitch("playerlooking"))
                MWBase::Environment::get().getWorld()->disableDeferredPreviewRotation();
        }
    }

    void MouseManager::mouseReleased(const SDL_MouseButtonEvent& arg, Uint8 id)
    {
        MWBase::Environment::get().getInputManager()->setJoystickLastUsed(false);

        // Letting go of a held press ends the hold, or clicks the target it was on when it never became one.
        if (id == SDL_BUTTON_LEFT && mHeldPress)
        {
            const HeldPress press = *mHeldPress;
            mHeldPress.reset();
            if (press.mHolding)
            {
                const osg::Vec2f onScreen = cursorOnScreen();
                MWGui::ControllerUi::pointerHoldEnd(onScreen.x(), onScreen.y());
            }
            else if (press.mFarthest < TouchGestures::sSlopMm * pointsPerMm() && usesControllerMenus())
            {
                const float uiScale = MWBase::Environment::get().getWindowManager()->getScalingFactor();
                MWGui::ControllerUi::pointerClicked(
                    static_cast<int>(press.mStart.x() / uiScale), static_cast<int>(press.mStart.y() / uiScale));
            }
        }

        if (mBindingsManager->isDetectingBindingState())
        {
            mBindingsManager->mouseReleased(arg, id);
        }
        else
        {
            bool guiMode = mGuiCursorEnabled;
            guiMode = MyGUI::InputManager::getInstance().injectMouseRelease(static_cast<int>(mGuiCursorX),
                          static_cast<int>(mGuiCursorY), SDLUtil::sdlMouseButtonToMyGui(id))
                && guiMode;

            if (mBindingsManager->isDetectingBindingState())
                return; // don't allow same mouseup to bind as initiated bind

            mBindingsManager->setPlayerControlsEnabled(mGuiCursorEnabled ? false : !guiMode);
            // A press may have opened the GUI, so the release still needs to clear its binding.
            mBindingsManager->mouseReleased(arg, id);
        }

        MWBase::Environment::get().getLuaManager()->inputEvent(
            { MWBase::LuaManager::InputEvent::MouseButtonReleased, arg.button });
    }

    void MouseManager::mouseWheelMoved(const SDL_MouseWheelEvent& arg)
    {
        MWBase::InputManager* input = MWBase::Environment::get().getInputManager();
        if (mBindingsManager->isDetectingBindingState() || (!mGuiCursorEnabled && !input->controlsDisabled()))
        {
            mBindingsManager->mouseWheelMoved(arg);
        }

        input->setJoystickLastUsed(false);
        MWBase::Environment::get().getLuaManager()->inputEvent({ MWBase::LuaManager::InputEvent::MouseWheel,
            MWBase::LuaManager::InputEvent::WheelChange{ arg.x, arg.y } });

        // In controller menus mode, the wheel works as the d-pad's up and down: it moves through lists, and zooms the
        // map.
        if (arg.y != 0 && usesControllerMenus())
        {
            menuMouseUsed();
            // An area of text scrolls by itself.
            const int steps = arg.y > 0 ? 1 : -1;
            if (!MWGui::ControllerUi::pointerWheel(static_cast<int>(mGuiCursorX), static_cast<int>(mGuiCursorY), steps))
                input->pressControllerMenuButton(
                    steps > 0 ? SDL_CONTROLLER_BUTTON_DPAD_UP : SDL_CONTROLLER_BUTTON_DPAD_DOWN);
            return;
        }

        if (mGuiCursorEnabled)
        {
            if (MyGUI::Widget* widget = MyGUI::InputManager::getInstance().getMouseFocusWidget())
                LuaUi::dispatchMouseWheel(widget, mGuiCursorX, mGuiCursorY, arg.preciseX, arg.preciseY);
        }
    }

    void MouseManager::mousePressed(const SDL_MouseButtonEvent& arg, Uint8 id)
    {
        MWBase::InputManager* input = MWBase::Environment::get().getInputManager();
        input->setJoystickLastUsed(false);
        bool guiMode = false;
        if (usesControllerMenus())
            menuMouseUsed();

        // In controller menus mode, the right button goes back, as B does, rather than closing every menu. The left
        // button clicks the menus' pointer targets.
        if (id == SDL_BUTTON_RIGHT && usesControllerMenus())
        {
            input->pressControllerMenuButton(SDL_CONTROLLER_BUTTON_B);
            return;
        }
        if (id == SDL_BUTTON_LEFT && usesControllerMenus())
        {
            const int x = static_cast<int>(mGuiCursorX);
            const int y = static_cast<int>(mGuiCursorY);
            if (MWGui::ControllerUi::pointerTakesHold(x, y))
            {
                mHeldPress = HeldPress{ SDL_GetTicks(), cursorInWindow() };
                return;
            }
            if (MWGui::ControllerUi::pointerClicked(x, y))
                return;
        }

        if (id == SDL_BUTTON_LEFT || id == SDL_BUTTON_RIGHT) // MyGUI only uses these mouse events
        {
            guiMode = mGuiCursorEnabled;
            guiMode = MyGUI::InputManager::getInstance().injectMousePress(static_cast<int>(mGuiCursorX),
                          static_cast<int>(mGuiCursorY), SDLUtil::sdlMouseButtonToMyGui(id))
                && guiMode;
            if (MyGUI::InputManager::getInstance().getMouseFocusWidget() != nullptr)
            {
                MyGUI::Button* b
                    = MyGUI::InputManager::getInstance().getMouseFocusWidget()->castType<MyGUI::Button>(false);
                if (b && b->getEnabled() && id == SDL_BUTTON_LEFT)
                {
                    MWBase::Environment::get().getWindowManager()->playSound(ESM::RefId::stringRefId("Menu Click"));
                }
            }
            MWBase::Environment::get().getWindowManager()->setCursorActive(true);
        }

        mBindingsManager->setPlayerControlsEnabled(mGuiCursorEnabled ? false : !guiMode);

        // Keep menu bindings such as Inventory active, but don't send gameplay bindings when Lua frees the cursor.
        // Don't trigger any mouse bindings while in settings menu or while input controls are disabled.
        if ((!mGuiCursorEnabled || MWBase::Environment::get().getWindowManager()->isGuiMode())
            && !MWBase::Environment::get().getWindowManager()->isSettingsWindowVisible() && !input->controlsDisabled())
            mBindingsManager->mousePressed(arg, id);
        MWBase::Environment::get().getLuaManager()->inputEvent(
            { MWBase::LuaManager::InputEvent::MouseButtonPressed, arg.button });
    }

    void MouseManager::menuMouseUsed()
    {
        mMenuMouseIdle = 0.f;
    }

    bool MouseManager::menuPointerShown() const
    {
        return MWInput::menuPointerShown(mMenuMouseIdle);
    }

    void MouseManager::updateCursorMode()
    {
        bool wasRelative = mInputWrapper->getMouseRelative();
        bool isRelative = mCursorMode == MWBase::CursorMode::Locked;

        // Relative mode locks the cursor and disables mouse acceleration. The other
        // modes use normal system cursor movement.
        mInputWrapper->setMouseRelative(isRelative);

        // Relative mode always confines the pointer. Confined mode does so without
        // using relative input, while Free mode allows the pointer to leave the window.
        mInputWrapper->setGrabPointer(mCursorMode != MWBase::CursorMode::Free);

        // we switched to non-relative mode, move our cursor to where the in-game
        // cursor is
        if (!isRelative && wasRelative != isRelative)
        {
            warpMouse();
        }
    }

    osg::Vec2f MouseManager::cursorInWindow() const
    {
        const float uiScale = MWBase::Environment::get().getWindowManager()->getScalingFactor();
        return { mGuiCursorX * uiScale, mGuiCursorY * uiScale };
    }

    osg::Vec2f MouseManager::cursorOnScreen() const
    {
        int width = 0;
        int height = 0;
        SDL_GetWindowSize(mWindow, &width, &height);
        const osg::Vec2f at = cursorInWindow();
        return { at.x() / std::max(1, width), at.y() / std::max(1, height) };
    }

    float MouseManager::pointsPerMm() const
    {
        float dpi = 0;
        const int display = SDL_GetWindowDisplayIndex(mWindow);
        if (display < 0 || SDL_GetDisplayDPI(display, &dpi, nullptr, nullptr) != 0)
            dpi = 0;
        // The pointer's position is in window points, so no points to pixels conversion is needed.
        return TouchGestures::pixelsPerMm(dpi, 1, 1);
    }

    void MouseManager::updateHeldPress()
    {
        if (!mHeldPress || mHeldPress->mHolding)
            return;
        // The menus can close under a press, such as when a gamepad closes them.
        if (!usesControllerMenus())
        {
            mHeldPress.reset();
            return;
        }
        // The same hold as a finger's starts placing an item, half a second without moving more than a little.
        if (!TouchGestures::isHold(mHeldPress->mDownTime, SDL_GetTicks(), mHeldPress->mFarthest, pointsPerMm()))
            return;
        const float uiScale = MWBase::Environment::get().getWindowManager()->getScalingFactor();
        const osg::Vec2f onScreen = cursorOnScreen();
        mHeldPress->mHolding = MWGui::ControllerUi::pointerHoldStart(static_cast<int>(mHeldPress->mStart.x() / uiScale),
            static_cast<int>(mHeldPress->mStart.y() / uiScale), onScreen.x(), onScreen.y(), true);
        // The target went away, such as when the list changed under the pointer.
        if (!mHeldPress->mHolding)
            mHeldPress.reset();
    }

    void MouseManager::update(float dt)
    {
        SDL_GetRelativeMouseState(&mMouseMoveX, &mMouseMoveY);
        updateHeldPress();
        // Closing the menus hides the pointer until the mouse is used in them again.
        if (!usesControllerMenus())
            mMenuMouseIdle.reset();
        else if (mMenuMouseIdle.has_value())
            *mMenuMouseIdle += dt;

        if (!mMouseLookEnabled)
            return;

        float xAxis = mBindingsManager->getActionValue(A_LookLeftRight) * 2.0f - 1.0f;
        float yAxis = mBindingsManager->getActionValue(A_LookUpDown) * 2.0f - 1.0f;
        if (xAxis == 0 && yAxis == 0)
            return;

        const float cameraSensitivity = Settings::input().mCameraSensitivity;
        const float rot[3] = {
            -yAxis * dt * 1000.0f * cameraSensitivity * (Settings::input().mInvertYAxis ? -1 : 1)
                * Settings::input().mCameraYMultiplier / 256.f,
            0.0f,
            -xAxis * dt * 1000.0f * cameraSensitivity * (Settings::input().mInvertXAxis ? -1 : 1) / 256.f,
        };

        // Only actually turn player when we're not in vanity mode
        bool playerLooking = MWBase::Environment::get().getInputManager()->getControlSwitch("playerlooking");
        if (!MWBase::Environment::get().getWorld()->vanityRotateCamera(rot) && playerLooking)
        {
            MWWorld::Player& player = MWBase::Environment::get().getWorld()->getPlayer();
            player.yaw(-rot[2]);
            player.pitch(-rot[0]);
        }
        else if (!playerLooking)
            MWBase::Environment::get().getWorld()->disableDeferredPreviewRotation();

        MWBase::Environment::get().getInputManager()->resetIdleTime();
    }

    bool MouseManager::injectMouseButtonPress(Uint8 button)
    {
        return MyGUI::InputManager::getInstance().injectMousePress(
            static_cast<int>(mGuiCursorX), static_cast<int>(mGuiCursorY), SDLUtil::sdlMouseButtonToMyGui(button));
    }

    bool MouseManager::injectMouseButtonRelease(Uint8 button)
    {
        return MyGUI::InputManager::getInstance().injectMouseRelease(
            static_cast<int>(mGuiCursorX), static_cast<int>(mGuiCursorY), SDLUtil::sdlMouseButtonToMyGui(button));
    }

    void MouseManager::injectMouseMove(float xMove, float yMove, float mouseWheelMove)
    {
        mGuiCursorX += xMove;
        mGuiCursorY += yMove;
        mMouseWheel += static_cast<int>(mouseWheelMove);

        const MyGUI::IntSize& viewSize = MyGUI::RenderManager::getInstance().getViewSize();
        mGuiCursorX = std::clamp<float>(mGuiCursorX, 0.f, viewSize.width - 1.f);
        mGuiCursorY = std::clamp<float>(mGuiCursorY, 0.f, viewSize.height - 1.f);

        MyGUI::InputManager::getInstance().injectMouseMove(
            static_cast<int>(mGuiCursorX), static_cast<int>(mGuiCursorY), mMouseWheel);
    }

    void MouseManager::setCursorPosition(const osg::Vec2f& position)
    {
        const MyGUI::IntSize& viewSize = MyGUI::RenderManager::getInstance().getViewSize();
        mGuiCursorX = std::clamp(position.x(), 0.f, static_cast<float>(viewSize.width - 1));
        mGuiCursorY = std::clamp(position.y(), 0.f, static_cast<float>(viewSize.height - 1));
        MyGUI::InputManager::getInstance().injectMouseMove(
            static_cast<int>(mGuiCursorX), static_cast<int>(mGuiCursorY), mMouseWheel);

        if (!mInputWrapper->getMouseRelative())
        {
            mLastWarpX = mGuiCursorX;
            mLastWarpY = mGuiCursorY;
            warpMouse();
        }

        MWBase::Environment::get().getWindowManager()->setCursorActive(true);
    }

    void MouseManager::warpMouse()
    {
        float guiUiScale = Settings::gui().mScalingFactor;
        mInputWrapper->warpMouse(
            static_cast<int>(mGuiCursorX * guiUiScale), static_cast<int>(mGuiCursorY * guiUiScale));
    }

    void MouseManager::warpMouseToWidget(MyGUI::Widget* widget)
    {
        float widgetX = widget->getAbsoluteCoord().left + widget->getWidth() / 2.f;
        float widgetY = widget->getAbsoluteCoord().top + widget->getHeight() / 4.f;
        if (std::abs(mGuiCursorX - widgetX) > 1 || std::abs(mGuiCursorY - widgetY) > 1)
        {
            mGuiCursorX = widgetX;
            mGuiCursorY = widgetY;
            // Remember where we warped to so we can ignore movement from this warp
            mLastWarpX = widgetX;
            mLastWarpY = widgetY;
            warpMouse();
        }
    }

}
