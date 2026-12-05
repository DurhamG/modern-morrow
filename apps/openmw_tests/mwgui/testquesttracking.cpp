#include "apps/openmw/mwgui/questtracking.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui::QuestTracking;

    TEST(MWGuiQuestTrackingTest, onlyAnUnfinishedQuestWithAJournalEntryShouldBeTrackable)
    {
        EXPECT_TRUE(isTrackable(true, false));
        EXPECT_FALSE(isTrackable(false, false));
        EXPECT_FALSE(isTrackable(true, true));
        EXPECT_FALSE(isTrackable(false, true));
    }

    TEST(MWGuiQuestTrackingTest, showingAllQuestsShouldLeaveOutNotesArchivedAndFinishedQuests)
    {
        EXPECT_TRUE(showsWithAllQuests(true, false, false, false));
        EXPECT_FALSE(showsWithAllQuests(false, false, false, false));
        EXPECT_FALSE(showsWithAllQuests(true, true, false, false));
        EXPECT_FALSE(showsWithAllQuests(true, false, true, false));
        EXPECT_FALSE(showsWithAllQuests(true, false, false, true));
    }

    TEST(MWGuiQuestTrackingTest, aBrandNewQuestShouldBeTrackedWhenAutomaticTrackingIsOn)
    {
        EXPECT_TRUE(tracksNewQuest(NewQuest{}, true));
        EXPECT_FALSE(tracksNewQuest(NewQuest{}, false));
    }

    TEST(MWGuiQuestTrackingTest, aNoteShouldNeverBeTracked)
    {
        NewQuest note;
        note.mNote = true;
        EXPECT_FALSE(tracksNewQuest(note, true));
        EXPECT_FALSE(tracksNewQuest(note, false));
    }

    TEST(MWGuiQuestTrackingTest, aNewStepOfAQuestShouldFollowThatQuestsTracking)
    {
        NewQuest step;
        step.mContinuesQuest = true;
        EXPECT_FALSE(tracksNewQuest(step, true));
        step.mQuestTracked = true;
        EXPECT_TRUE(tracksNewQuest(step, true));
        EXPECT_TRUE(tracksNewQuest(step, false));
    }

    TEST(MWGuiQuestTrackingTest, aQuestShouldBeFinishedWhenAnotherQuestWithItsNameIs)
    {
        FinishedNames names;
        names.add("Corprus Cure", true);
        names.add("Corprus Cure", false);
        EXPECT_TRUE(names.isFinished("Corprus Cure", false));
        EXPECT_TRUE(names.isFinished("Corprus Cure", true));
    }

    TEST(MWGuiQuestTrackingTest, namesShouldMatchWhateverTheirCase)
    {
        FinishedNames names;
        names.add("Corprus Cure", true);
        EXPECT_TRUE(names.isFinished("corprus cure", false));
    }

    TEST(MWGuiQuestTrackingTest, aQuestShouldStayUnfinishedWhenNoQuestWithItsNameIsFinished)
    {
        FinishedNames names;
        names.add("Corprus Cure", false);
        names.add("Sleepers Awake", true);
        EXPECT_FALSE(names.isFinished("Corprus Cure", false));
    }

    TEST(MWGuiQuestTrackingTest, aQuestWithoutANameShouldOnlyBeFinishedByItself)
    {
        FinishedNames names;
        names.add("", true);
        EXPECT_FALSE(names.isFinished("", false));
        EXPECT_TRUE(names.isFinished("", true));
    }
}
