#include "apps/openmw/mwmechanics/magickaregeneration.hpp"

#include <gtest/gtest.h>

namespace MWMechanics
{
    namespace
    {
        TEST(MWMechanicsMagickaRegenerationTest, anEmptyPoolShouldFillInTheTimeSet)
        {
            EXPECT_FLOAT_EQ(regenerateMagicka(0, 100, 30, 30, false), 100);
            EXPECT_FLOAT_EQ(regenerateMagicka(0, 100, 30, 60, false), 50);
            EXPECT_FLOAT_EQ(regenerateMagicka(20, 250, 3, 300, false), 22.5f);
        }

        TEST(MWMechanicsMagickaRegenerationTest, zeroShouldTurnItOff)
        {
            EXPECT_FLOAT_EQ(regenerateMagicka(20, 100, 10, 0, false), 20);
        }

        TEST(MWMechanicsMagickaRegenerationTest, itShouldStopAtTheMaximum)
        {
            EXPECT_FLOAT_EQ(regenerateMagicka(99.5f, 100, 1, 60, false), 100);
            EXPECT_FLOAT_EQ(regenerateMagicka(0, 100, 1000, 60, false), 100);
        }

        TEST(MWMechanicsMagickaRegenerationTest, magickaAboveTheMaximumShouldBeUnchanged)
        {
            EXPECT_FLOAT_EQ(regenerateMagicka(120, 100, 1, 60, false), 120);
        }

        TEST(MWMechanicsMagickaRegenerationTest, stuntedMagickaShouldStopIt)
        {
            EXPECT_FLOAT_EQ(regenerateMagicka(20, 100, 10, 60, true), 20);
        }

        TEST(MWMechanicsMagickaRegenerationTest, noMaximumShouldGiveNoMagicka)
        {
            EXPECT_FLOAT_EQ(regenerateMagicka(0, 0, 10, 60, false), 0);
        }
    }
}
