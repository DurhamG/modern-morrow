#include "breathmeter.hpp"

#include <algorithm>
#include <cmath>

#include <MyGUI_ImageBox.h>
#include <MyGUI_TextBox.h>
#include <osg/Math>

#include "controllerscreen.hpp"
#include "questcompass.hpp"

namespace MWGui
{
    namespace Breath
    {
        float fraction(float timeLeft, float maxTime)
        {
            if (maxTime <= 0.f)
                return 0.f;
            return std::clamp(timeLeft / maxTime, 0.f, 1.f);
        }

        int top(bool compassShown)
        {
            constexpr int gap = 8;
            return compassShown ? Compass::sTop + Compass::sHeight + gap : Compass::sTop;
        }

        float pulse(float seconds)
        {
            return (std::cos(seconds * 2.f * osg::PIf) + 2.f) / 3.f;
        }
    }

    namespace
    {
        constexpr int sWidth = 300;
        constexpr int sHeight = 50;
        constexpr int sPadding = 16;
        constexpr int sBarHeight = 8;
        constexpr int sBarTop = sHeight - sPadding + 4 - sBarHeight;
        constexpr int sBarWidth = sWidth - 2 * sPadding;
        const MyGUI::Colour sBreathColour = MyGUI::Colour::parse("#6cb4d4");
    }

    BreathMeter::BreathMeter(MyGUI::Widget* parent)
    {
        using namespace ControllerUi;
        mRoot = parent->createWidget<MyGUI::Widget>({},
            MyGUI::IntCoord((parent->getWidth() - sWidth) / 2, Breath::top(false), sWidth, sHeight),
            MyGUI::Align::Default);
        mRoot->setNeedMouseFocus(false);
        mRoot->setVisible(false);
        addRect(mRoot, 0, 0, sWidth, sHeight, sPanelColour, 0.55f);
        addRect(mRoot, 0, sHeight - 1, sWidth, 1, sAccentColour, 0.6f);
        mLabel = addText(mRoot, sPadding, 4, sBarWidth, 24, "#{sBreath}", sFontNormal, sBrightColour,
            MyGUI::Align::Left | MyGUI::Align::VCenter);
        addRect(mRoot, sPadding, sBarTop, sBarWidth, sBarHeight, MyGUI::Colour::Black, 0.6f);
        mDrowningGlow = addRect(mRoot, sPadding, sBarTop, sBarWidth, sBarHeight, sWorseColour);
        mDrowningGlow->setVisible(false);
        mFill = addRect(mRoot, sPadding, sBarTop, sBarWidth, sBarHeight, sBreathColour, 0.9f);
        for (std::size_t i = 0; i < mRoot->getChildCount(); ++i)
            mRoot->getChildAt(i)->setNeedMouseFocus(false);
    }

    BreathMeter::~BreathMeter() = default;

    void BreathMeter::setVisible(bool visible)
    {
        mRoot->setVisible(visible);
    }

    void BreathMeter::setTimeLeft(float timeLeft, float maxTime)
    {
        const float fraction = Breath::fraction(timeLeft, maxTime);
        const int filled = static_cast<int>(std::round(sBarWidth * fraction));
        mFill->setVisible(filled > 0);
        mFill->setSize(filled, sBarHeight);

        const bool drowning = filled == 0;
        // The glow starts at its brightest each time the player starts drowning.
        if (drowning && !mDrowning)
            mDrowningTime = 0.f;
        mDrowning = drowning;
        mDrowningGlow->setVisible(drowning);
        mLabel->setTextColour(drowning ? ControllerUi::sWorseColour : ControllerUi::sBrightColour);
    }

    void BreathMeter::update(float duration, bool compassShown)
    {
        if (!mRoot->getVisible())
            return;
        // The HUD changes size with the window, so the meter is centred again each frame.
        mRoot->setPosition((mRoot->getParent()->getWidth() - sWidth) / 2, Breath::top(compassShown));
        if (mDrowning)
        {
            mDrowningTime += duration;
            mDrowningGlow->setAlpha(Breath::pulse(mDrowningTime));
        }
    }
}
