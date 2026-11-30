#ifndef MWGUI_BREATHMETER_H
#define MWGUI_BREATHMETER_H

namespace MyGUI
{
    class Widget;
    class ImageBox;
    class TextBox;
}

namespace MWGui
{
    namespace Breath
    {
        /// How full the breath bar is, from 1 with a full breath to 0 once the player has none left.
        float fraction(float timeLeft, float maxTime);

        /// The top of the breath meter on the HUD, which is 720 units tall. It sits just below the quest compass
        /// when the compass shows, and in the compass's place when it doesn't.
        int top(bool compassShown);

        /// How strongly the empty bar glows red, from a third to full, after drowning for this many seconds. It
        /// starts at full and pulses once a second.
        float pulse(float seconds);
    }

    /// The meter at the top of the HUD that shows how much breath is left while the player is underwater.
    class BreathMeter
    {
    public:
        explicit BreathMeter(MyGUI::Widget* parent);
        ~BreathMeter();

        void setVisible(bool visible);
        void setTimeLeft(float timeLeft, float maxTime);
        void update(float duration, bool compassShown);

    private:
        MyGUI::Widget* mRoot = nullptr;
        MyGUI::TextBox* mLabel = nullptr;
        MyGUI::ImageBox* mFill = nullptr;
        MyGUI::ImageBox* mDrowningGlow = nullptr;
        bool mDrowning = false;
        float mDrowningTime = 0.f;
    };
}

#endif
