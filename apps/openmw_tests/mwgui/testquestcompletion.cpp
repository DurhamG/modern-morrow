#include "apps/openmw/mwgui/questcompletion.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui::QuestCompletion;

    Quest quest(std::string id, std::string name, bool started = false, bool finished = false)
    {
        return Quest{ std::move(id), std::move(name), started || finished, finished };
    }

    Data houses()
    {
        Data data;
        data.mLines = { { "Hlaalu", { "HH_" } }, { "Redoran", { "HR_" } }, { "Telvanni", { "HT_" } } };
        data.mChoices
            = { { "Great Houses", { { "Hlaalu", { "HH_" } }, { "Redoran", { "HR_" } }, { "Telvanni", { "HT_" } } } } };
        return data;
    }

    TEST(MWGuiQuestCompletionTest, everyQuestShouldCountAndTheFinishedOnesShouldBeCounted)
    {
        const Result result
            = compute({ quest("A", "One", false, true), quest("B", "Two", true), quest("C", "Three") }, Data{});
        EXPECT_EQ(result.mFinished, 1);
        EXPECT_EQ(result.mTotal, 3);
    }

    TEST(MWGuiQuestCompletionTest, questsWithTheSameNameShouldCountOnceAndBeFinishedWhenAnyIs)
    {
        const Result result = compute({ quest("BM_Airship", "The Patchwork Airship"),
                                          quest("bm_airship_a", "the patchwork airship", false, true) },
            Data{});
        EXPECT_EQ(result.mFinished, 1);
        EXPECT_EQ(result.mTotal, 1);
    }

    TEST(MWGuiQuestCompletionTest, questsWithoutANameShouldBeKeptApart)
    {
        const Result result = compute({ quest("VA_VampChild", ""), quest("CO_Estate", "") }, Data{});
        EXPECT_EQ(result.mTotal, 2);
    }

    TEST(MWGuiQuestCompletionTest, onlyTheBranchThePlayerStartedMostShouldCount)
    {
        const Result result = compute(
            { quest("HH_A", "Hlaalu A", true), quest("HH_B", "Hlaalu B"), quest("HR_A", "Redoran A", true),
                quest("HR_B", "Redoran B", false, true), quest("HR_C", "Redoran C"), quest("HT_A", "Telvanni A") },
            houses());
        // Redoran's three count, and so does the Hlaalu quest the player started. The other Hlaalu and the Telvanni
        // quests don't.
        EXPECT_EQ(result.mTotal, 4);
        EXPECT_EQ(result.mFinished, 1);
    }

    TEST(MWGuiQuestCompletionTest, beforeAnyBranchIsStartedTheBiggestShouldCount)
    {
        const Result result
            = compute({ quest("HH_A", "Hlaalu A"), quest("HR_A", "Redoran A"), quest("HR_B", "Redoran B"),
                          quest("HT_A", "Telvanni A"), quest("MS_A", "Misc") },
                houses());
        EXPECT_EQ(result.mTotal, 3);
    }

    TEST(MWGuiQuestCompletionTest, theBreakdownShouldFollowTheDataAndEndWithTheUnmatchedQuests)
    {
        Data data;
        data.mLines = { { "QuestLineMainQuest", { "A1_", "B1_" } }, { "QuestLineTemple", { "TT_" } },
            { "QuestLineDaedric", { "DA_" } } };
        const Result result = compute({ quest("tt_one", "Temple One", false, true), quest("A1_One", "Main One"),
                                          quest("B1_Two", "Main Two", false, true), quest("ModQuest", "Mod") },
            data);
        ASSERT_EQ(result.mLines.size(), 3);
        EXPECT_EQ(result.mLines[0].mKey, "QuestLineMainQuest");
        EXPECT_EQ(result.mLines[0].mFinished, 1);
        EXPECT_EQ(result.mLines[0].mTotal, 2);
        EXPECT_EQ(result.mLines[1].mKey, "QuestLineTemple");
        EXPECT_EQ(result.mLines[1].mTotal, 1);
        // The Daedric line has no quests, so it isn't listed. The mod's quest is last, with no key.
        EXPECT_EQ(result.mLines[2].mKey, "");
        EXPECT_EQ(result.mLines[2].mTotal, 1);
    }

    TEST(MWGuiQuestCompletionTest, eachLineShouldListTheQuestsThatCountAndHaveNotStarted)
    {
        const Result result = compute(
            { quest("HH_A", "Hlaalu A"), quest("HR_A", "Redoran A", true), quest("HR_B", "Redoran B"),
                quest("hr_b_step", "Redoran B"), quest("HR_C", "Redoran C", false, true), quest("HT_A", "Telvanni A") },
            houses());
        ASSERT_EQ(result.mLines.size(), 1);
        // Both IDs of the quest named "Redoran B" can start it. The other houses' quests don't count.
        EXPECT_EQ(result.mLines[0].mNotStarted, (std::vector<std::string>{ "HR_B", "hr_b_step" }));
    }

    TEST(MWGuiQuestCompletionTest, thePercentageShouldRoundDownAndOnlyBeAHundredWhenAllAreFinished)
    {
        EXPECT_EQ(percent(66, 442), 14);
        EXPECT_EQ(percent(441, 442), 99);
        EXPECT_EQ(percent(442, 442), 100);
        EXPECT_EQ(percent(0, 0), 0);
    }

    TEST(MWGuiQuestCompletionTest, theDataFileShouldBeRead)
    {
        std::vector<std::string> problems;
        const Data data = parse(R"(
lines:
  - key: QuestLineMainQuest
    ids: [A1_, A2_]
choices:
  - name: Great Houses
    branches:
      - name: Hlaalu
        ids: [HH_]
      - name: Redoran
        ids: [HR_]
)",
            problems);
        EXPECT_TRUE(problems.empty());
        ASSERT_EQ(data.mLines.size(), 1);
        EXPECT_EQ(data.mLines[0].mName, "QuestLineMainQuest");
        EXPECT_EQ(data.mLines[0].mIdPrefixes, (std::vector<std::string>{ "A1_", "A2_" }));
        ASSERT_EQ(data.mChoices.size(), 1);
        EXPECT_EQ(data.mChoices[0].mBranches.size(), 2);
        EXPECT_EQ(data.mChoices[0].mBranches[1].mIdPrefixes, std::vector<std::string>{ "HR_" });
    }

    TEST(MWGuiQuestCompletionTest, aBrokenEntryShouldBeReportedAndLeftOut)
    {
        std::vector<std::string> problems;
        const Data data = parse(R"(
lines:
  - key: QuestLineMainQuest
  - key: QuestLineTemple
    ids: [TT_]
choices:
  - name: Only one
    branches:
      - name: Hlaalu
        ids: [HH_]
)",
            problems);
        EXPECT_EQ(problems.size(), 2);
        EXPECT_EQ(data.mLines.size(), 1);
        EXPECT_TRUE(data.mChoices.empty());
    }
}
