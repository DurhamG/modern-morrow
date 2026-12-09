#include "apps/openmw/mwgui/dialoguelinks.hpp"

#include <gtest/gtest.h>

namespace MWGui
{
    namespace
    {
        // A cursor as MyGUI gives it: 2 pixels wide, as tall as the line.
        MyGUI::IntCoord cursor(int left, int top)
        {
            return MyGUI::IntCoord(left, top, 2, 24);
        }

        TEST(MWGuiDialogueLinksTest, wordOnOneLineShouldHaveOneBox)
        {
            const std::vector<MyGUI::IntCoord> boxes
                = dialogueLinkBoxes({ cursor(100, 50), cursor(110, 50), cursor(118, 50), cursor(130, 50) });
            ASSERT_EQ(boxes.size(), 1u);
            EXPECT_EQ(boxes[0], MyGUI::IntCoord(100, 50, 30, 24));
        }

        TEST(MWGuiDialogueLinksTest, boxShouldEndAtTheLastCharacterNotAfterIt)
        {
            const std::vector<MyGUI::IntCoord> boxes = dialogueLinkBoxes({ cursor(100, 50), cursor(110, 50) });
            ASSERT_EQ(boxes.size(), 1u);
            EXPECT_EQ(boxes[0], MyGUI::IntCoord(100, 50, 10, 24));
            EXPECT_TRUE(boxes[0].inside(MyGUI::IntPoint(105, 60)));
            EXPECT_FALSE(boxes[0].inside(MyGUI::IntPoint(112, 60)));
            EXPECT_FALSE(boxes[0].inside(MyGUI::IntPoint(98, 60)));
        }

        TEST(MWGuiDialogueLinksTest, topicWrappedOntoTheNextLineShouldHaveABoxOnEach)
        {
            // A topic of two words, split where the answer wraps. The space after the first word ends the first line.
            const std::vector<MyGUI::IntCoord> boxes = dialogueLinkBoxes(
                { cursor(400, 50), cursor(420, 50), cursor(440, 50), cursor(0, 74), cursor(14, 74), cursor(30, 74) });
            ASSERT_EQ(boxes.size(), 2u);
            EXPECT_EQ(boxes[0], MyGUI::IntCoord(400, 50, 52, 24));
            EXPECT_EQ(boxes[1], MyGUI::IntCoord(0, 74, 30, 24));
        }

        TEST(MWGuiDialogueLinksTest, noCharactersShouldHaveNoBoxes)
        {
            EXPECT_TRUE(dialogueLinkBoxes({}).empty());
            EXPECT_TRUE(dialogueLinkBoxes({ cursor(100, 50) }).empty());
        }
    }
}
