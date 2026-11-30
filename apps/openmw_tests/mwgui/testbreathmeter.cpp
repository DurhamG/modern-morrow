#include "apps/openmw/mwgui/breathmeter.hpp"
#include "apps/openmw/mwgui/questcompass.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui;

    TEST(MWGuiBreathMeterTest, theBarShouldShowTheShareOfBreathLeft)
    {
        EXPECT_FLOAT_EQ(Breath::fraction(20.f, 20.f), 1.f);
        EXPECT_FLOAT_EQ(Breath::fraction(5.f, 20.f), 0.25f);
        EXPECT_FLOAT_EQ(Breath::fraction(0.f, 20.f), 0.f);
    }

    TEST(MWGuiBreathMeterTest, theBarShouldStayBetweenEmptyAndFull)
    {
        EXPECT_FLOAT_EQ(Breath::fraction(-3.f, 20.f), 0.f);
        EXPECT_FLOAT_EQ(Breath::fraction(25.f, 20.f), 1.f);
        EXPECT_FLOAT_EQ(Breath::fraction(5.f, 0.f), 0.f);
    }

    TEST(MWGuiBreathMeterTest, theMeterShouldSitBelowTheCompassWhenItShows)
    {
        EXPECT_EQ(Breath::top(false), Compass::sTop);
        EXPECT_GT(Breath::top(true), Compass::sTop + Compass::sHeight);
    }

    TEST(MWGuiBreathMeterTest, theDrowningGlowShouldStartBrightAndPulseOnceASecond)
    {
        EXPECT_FLOAT_EQ(Breath::pulse(0.f), 1.f);
        EXPECT_NEAR(Breath::pulse(0.5f), 1.f / 3.f, 1e-5f);
        EXPECT_NEAR(Breath::pulse(1.f), 1.f, 1e-5f);
        for (float t = 0.f; t < 2.f; t += 0.05f)
        {
            EXPECT_GE(Breath::pulse(t), 1.f / 3.f - 1e-5f);
            EXPECT_LE(Breath::pulse(t), 1.f + 1e-5f);
        }
    }
}
