#include "apps/openmw/mwgui/replyfit.hpp"

#include <array>
#include <vector>

#include <gtest/gtest.h>

namespace MWGui::ReplyFit
{
    namespace
    {
        constexpr std::array<TextSize, 2> sSizes = { { { 18, 24 }, { 15, 20 } } };
        // The dialogue panel's list of replies.
        constexpr int sListHeight = 228;

        // A reply that takes some lines at the large size, and others at the small one.
        auto reply(int large, int small)
        {
            return [=](const TextSize& size) { return size.mFontHeight == 18 ? large : small; };
        }

        TEST(MWGuiReplyFitTest, aReplyOfMoreThanFourLinesShouldFitAtTheLargeSize)
        {
            EXPECT_EQ(chooseSize(sSizes, sListHeight, reply(5, 4)).mFontHeight, 18);
            EXPECT_GE(maxLines(sListHeight, sSizes[0]), 5);
        }

        TEST(MWGuiReplyFitTest, aReplyTooLongForTheLargeSizeShouldUseTheSmallOne)
        {
            EXPECT_EQ(chooseSize(sSizes, sListHeight, reply(9, 7)).mFontHeight, 18);
            EXPECT_EQ(chooseSize(sSizes, sListHeight, reply(10, 8)).mFontHeight, 15);
        }

        TEST(MWGuiReplyFitTest, aReplyTooLongForEverySizeShouldUseTheSmallest)
        {
            EXPECT_EQ(chooseSize(sSizes, sListHeight, reply(40, 32)).mFontHeight, 15);
        }

        TEST(MWGuiReplyFitTest, aRowWithTheMostLinesShouldFitInTheList)
        {
            for (const TextSize& size : sSizes)
            {
                const int lines = maxLines(sListHeight, size);
                EXPECT_LE(rowHeight(lines, size), sListHeight);
                EXPECT_GT(rowHeight(lines + 1, size), sListHeight);
            }
        }

        TEST(MWGuiReplyFitTest, aReplyThatFitsShouldHaveOnePage)
        {
            EXPECT_EQ(pages(1, 10), std::vector<int>{ 1 });
            EXPECT_EQ(pages(10, 10), std::vector<int>{ 10 });
        }

        TEST(MWGuiReplyFitTest, aReplyTooLongForTheListShouldKeepEveryLineInItsPages)
        {
            EXPECT_EQ(pages(11, 10), (std::vector<int>{ 10, 1 }));
            EXPECT_EQ(pages(20, 10), (std::vector<int>{ 10, 10 }));
            EXPECT_EQ(pages(27, 10), (std::vector<int>{ 10, 10, 7 }));
        }

        TEST(MWGuiReplyFitTest, aListTooShortForALineShouldStillTakeOne)
        {
            EXPECT_EQ(maxLines(12, sSizes[0]), 1);
        }
    }
}
