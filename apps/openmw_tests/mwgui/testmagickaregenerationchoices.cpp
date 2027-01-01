#include "apps/openmw/mwgui/magickaregenerationchoices.hpp"

#include <gtest/gtest.h>

namespace MWGui
{
    namespace
    {
        int shown(int value)
        {
            return sMagickaRegenerationChoices[nearestMagickaRegenerationChoice(value)];
        }

        TEST(MWGuiMagickaRegenerationChoicesTest, aValueShouldShowAsTheNearestChoice)
        {
            EXPECT_EQ(shown(0), 0);
            EXPECT_EQ(shown(60), 60);
            EXPECT_EQ(shown(100), 90);
            EXPECT_EQ(shown(1000), 300);
        }

        TEST(MWGuiMagickaRegenerationChoicesTest, aShortTimeShouldNotShowAsOff)
        {
            EXPECT_EQ(shown(1), 30);
        }

        TEST(MWGuiMagickaRegenerationChoicesTest, steppingShouldMoveAlongTheChoices)
        {
            EXPECT_EQ(stepMagickaRegenerationChoice(0, 1, false), 30);
            EXPECT_EQ(stepMagickaRegenerationChoice(120, 1, false), 150);
            EXPECT_EQ(stepMagickaRegenerationChoice(30, -1, false), 0);
        }

        TEST(MWGuiMagickaRegenerationChoicesTest, steppingPastAnEndShouldStopOrWrap)
        {
            EXPECT_EQ(stepMagickaRegenerationChoice(300, 1, false), 300);
            EXPECT_EQ(stepMagickaRegenerationChoice(0, -1, false), 0);
            EXPECT_EQ(stepMagickaRegenerationChoice(300, 1, true), 0);
            EXPECT_EQ(stepMagickaRegenerationChoice(0, -1, true), 300);
        }
    }
}
