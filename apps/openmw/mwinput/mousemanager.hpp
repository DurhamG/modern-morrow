#ifndef MWINPUT_MWMOUSEMANAGER_H
#define MWINPUT_MWMOUSEMANAGER_H

#include <components/sdlutil/events.hpp>
#include <components/settings/settings.hpp>
#include <osg/Vec2f>

#include <cstdint>
#include <optional>

#include "../mwbase/inputmanager.hpp"

namespace SDLUtil
{
    class InputWrapper;
}

namespace MWInput
{
    class BindingsManager;

    class MouseManager : public SDLUtil::MouseListener
    {
    public:
        MouseManager(BindingsManager* bindingsManager, SDLUtil::InputWrapper* inputWrapper, SDL_Window* window);

        virtual ~MouseManager() = default;

        void updateCursorMode();
        void update(float dt);

        void setCursorMode(MWBase::CursorMode mode) { mCursorMode = mode; }
        MWBase::CursorMode getCursorMode() const { return mCursorMode; }
        void setCursorPosition(const osg::Vec2f& position);
        osg::Vec2f getCursorPosition() const { return { mGuiCursorX, mGuiCursorY }; }

        void mouseMoved(const SDLUtil::MouseMotionEvent& arg) override;
        void mousePressed(const SDL_MouseButtonEvent& arg, Uint8 id) override;
        void mouseReleased(const SDL_MouseButtonEvent& arg, Uint8 id) override;
        void mouseWheelMoved(const SDL_MouseWheelEvent& arg) override;

        bool injectMouseButtonPress(Uint8 button);
        bool injectMouseButtonRelease(Uint8 button);

        /// Whether the mouse works a controller menu now: controller menus mode is on and one of its menus shows.
        bool usesControllerMenus() const;
        /// Whether the controller menus show the mouse pointer: only for a while after the mouse was used in them.
        bool menuPointerShown() const;
        void injectMouseMove(float xMove, float yMove, float mouseWheelMove);
        void warpMouse();
        void warpMouseToWidget(MyGUI::Widget* widget);

        void setMouseLookEnabled(bool enabled) { mMouseLookEnabled = enabled; }
        void setGuiCursorEnabled(bool enabled) { mGuiCursorEnabled = enabled; }

        int getMouseMoveX() const { return mMouseMoveX; }
        int getMouseMoveY() const { return mMouseMoveY; }

    private:
        // A left press in controller menus on a target that takes a hold, such as an item in the inventory. It waits
        // to see whether it becomes a hold before it clicks, since a click acts at once, such as equipping the
        // selected item, and the hold could no longer start. Positions are in window points.
        struct HeldPress
        {
            std::uint32_t mDownTime = 0;
            osg::Vec2f mStart;
            float mFarthest = 0.f;
            bool mHolding = false;
        };

        /// The pointer in window points.
        osg::Vec2f cursorInWindow() const;
        /// The pointer on the screen, from 0 to 1 with (0, 0) the top left corner.
        osg::Vec2f cursorOnScreen() const;
        float pointsPerMm() const;
        void updateHeldPress();

        BindingsManager* mBindingsManager;
        SDLUtil::InputWrapper* mInputWrapper;
        SDL_Window* mWindow;
        std::optional<HeldPress> mHeldPress;

        float mGuiCursorX;
        float mGuiCursorY;
        int mMouseWheel;
        bool mMouseLookEnabled;
        bool mGuiCursorEnabled;
        MWBase::CursorMode mCursorMode;
        float mLastWarpX;
        float mLastWarpY;

        int mMouseMoveX;
        int mMouseMoveY;

        // How long ago the mouse was moved, clicked or turned in the controller menus, in seconds, or none since they
        // opened.
        std::optional<float> mMenuMouseIdle;
        void menuMouseUsed();
    };
}
#endif
