#include "apps/openmw/mwgui/queststarts.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui::QuestStarts;
    using ESM::DialogueCondition;

    ESM::RefId id(std::string_view name)
    {
        return ESM::RefId::stringRefId(name);
    }

    DialogueCondition condition(DialogueCondition::Function function, std::string_view variable,
        DialogueCondition::Comparison comparison, int value)
    {
        DialogueCondition result;
        result.mFunction = function;
        result.mVariable = variable;
        result.mComparison = comparison;
        result.mValue = value;
        return result;
    }

    DialogueCondition stageIs(std::string_view quest, DialogueCondition::Comparison comparison, int value)
    {
        return condition(DialogueCondition::Function_Journal, quest, comparison, value);
    }

    DialogueCondition choiceIs(int value)
    {
        return condition(DialogueCondition::Function_Choice, "", DialogueCondition::Comp_Eq, value);
    }

    ESM::DialInfo line(std::string_view lineId, std::string_view speaker, std::string_view result,
        std::vector<DialogueCondition> conditions = {})
    {
        ESM::DialInfo info;
        info.mId = id(lineId);
        info.mActor = speaker.empty() ? ESM::RefId() : id(speaker);
        info.mResultScript = result;
        info.mSelects = std::move(conditions);
        return info;
    }

    ESM::Dialogue topic(
        std::string_view name, std::vector<ESM::DialInfo> lines, ESM::Dialogue::Type type = ESM::Dialogue::Topic)
    {
        ESM::Dialogue dialogue;
        dialogue.mId = id(name);
        dialogue.mStringId = name;
        dialogue.mType = type;
        dialogue.mInfo.assign(lines.begin(), lines.end());
        return dialogue;
    }

    ESM::RefId noFaction(const ESM::RefId&)
    {
        return ESM::RefId();
    }

    TEST(MWGuiQuestStartsTest, aLineThatSetsAQuestNotStartedYetShouldStartIt)
    {
        using Started = std::vector<std::pair<ESM::RefId, int>>;
        EXPECT_EQ(questsStarted(line("1", "fargoth", "Journal MS_FargothRing 10")),
            (Started{ { id("ms_fargothring"), 10 } }));
        EXPECT_EQ(questsStarted(line("1", "fargoth", "Journal MS_FargothRing 5\nJournal MS_FargothRing 10")),
            (Started{ { id("ms_fargothring"), 10 } }));
        EXPECT_EQ(questsStarted(line("1", "fargoth", "Journal MS_FargothRing 10",
                      { stageIs("MS_FargothRing", DialogueCondition::Comp_Ls, 10) })),
            (Started{ { id("ms_fargothring"), 10 } }));
    }

    TEST(MWGuiQuestStartsTest, aQuestWithNoJournalEntryAfterItsStartShouldBeANote)
    {
        // rules_blades has one entry, at 1, which Elone's line about the rules writes.
        EXPECT_TRUE(isNote(1, { 1 }));
        EXPECT_TRUE(isNote(10, { 1, 10 }));
        EXPECT_TRUE(isNote(10, {}));
        EXPECT_FALSE(isNote(10, { 10, 100 }));
        EXPECT_FALSE(isNote(1, { 100, 1 }));
    }

    TEST(MWGuiQuestStartsTest, aLineForAQuestAlreadyUnderWayShouldNotStartIt)
    {
        EXPECT_TRUE(questsStarted(line("1", "fargoth", "Journal MS_FargothRing 100",
                                      { stageIs("MS_FargothRing", DialogueCondition::Comp_Ge, 10) }))
                .empty());
        EXPECT_TRUE(questsStarted(line("1", "fargoth", "Journal MS_FargothRing 0")).empty());
    }

    TEST(MWGuiQuestStartsTest, aLineThatNeedsAnotherQuestShouldStillStartThisOne)
    {
        EXPECT_EQ(questsStarted(line("1", "caius cosades", "Journal A1_2_AntabolisInformant 1",
                      { stageIs("A1_1_FindSpymaster", DialogueCondition::Comp_Ge, 14) })),
            (std::vector<std::pair<ESM::RefId, int>>{ { id("a1_2_antabolisinformant"), 1 } }));
    }

    TEST(MWGuiQuestStartsTest, pcJoinFactionWithoutAFactionShouldJoinTheLinesOrTheSpeakersFaction)
    {
        EXPECT_EQ(factionsJoined(line("1", "", "PCJoinFaction \"Fighters Guild\""), ESM::RefId()),
            std::vector<ESM::RefId>{ id("fighters guild") });
        ESM::DialInfo guild = line("1", "", "PCJoinFaction");
        guild.mFaction = id("Mages Guild");
        EXPECT_EQ(factionsJoined(guild, id("Thieves Guild")), std::vector<ESM::RefId>{ id("mages guild") });
        EXPECT_EQ(factionsJoined(line("1", "nileno dorvayn", "player->PCJoinFaction"), id("Hlaalu")),
            std::vector<ESM::RefId>{ id("hlaalu") });
        EXPECT_TRUE(factionsJoined(line("1", "", "Journal A 10"), id("Hlaalu")).empty());
    }

    TEST(MWGuiQuestStartsTest, pcRaiseRankShouldJoinTheFactionItRaises)
    {
        ESM::DialInfo guild = line("1", "", "PCRaiseRank\nModDisposition 5");
        guild.mFaction = id("Fighters Guild");
        EXPECT_EQ(factionsJoined(guild, ESM::RefId()), std::vector<ESM::RefId>{ id("fighters guild") });
        EXPECT_EQ(factionsJoined(line("1", "", "player->PCRaiseRank, \"Mages Guild\" ; promote"), ESM::RefId()),
            std::vector<ESM::RefId>{ id("mages guild") });
        EXPECT_TRUE(factionsJoined(line("1", "", "PCRaiseRanks\n; PCRaiseRank"), id("Hlaalu")).empty());
    }

    TEST(MWGuiQuestStartsTest, anAnswerShouldBeAskedByTheLinesThatOfferItsChoiceFromTheSameSpeaker)
    {
        const std::vector<ESM::DialInfo> lines{
            line("ask", "hasphat antabolis", "Choice \"Yes\" 1 \"No\" 2"),
            line("other", "someone else", "Choice \"Sure\" 1"),
            line("yes", "hasphat antabolis", "Journal A_Quest 10", { choiceIs(1) }),
        };
        const std::vector<const ESM::DialInfo*> asking = askingLines(lines, lines[2]);
        ASSERT_EQ(asking.size(), 1u);
        EXPECT_EQ(asking[0]->mId, id("ask"));
        EXPECT_TRUE(askingLines(lines, lines[0]).empty());
    }

    TEST(MWGuiQuestStartsTest, aStartShouldBeHeardFromItsLineOrTheLinesAskingItsQuestion)
    {
        const ESM::Dialogue dialogue = topic("little secret",
            {
                line("ask", "hasphat antabolis", "Choice \"Yes\" 1 \"No\" 2"),
                line("yes", "hasphat antabolis", "Journal A_Quest 10", { choiceIs(1) }),
                line("plain", "fargoth", "Journal MS_FargothRing 10"),
            });
        const std::vector<Start> starts = startsIn(dialogue, noFaction);
        ASSERT_EQ(starts.size(), 2u);
        EXPECT_EQ(starts[0].mQuest, id("a_quest"));
        EXPECT_EQ(starts[0].mStage, 10);
        EXPECT_EQ(starts[0].mSpeaker, id("hasphat antabolis"));
        EXPECT_EQ(starts[0].mLines, std::vector<ESM::RefId>{ id("ask") });
        EXPECT_FALSE(starts[0].mGreeting);
        EXPECT_EQ(starts[1].mQuest, id("ms_fargothring"));
        EXPECT_EQ(starts[1].mLines, std::vector<ESM::RefId>{ id("plain") });
    }

    TEST(MWGuiQuestStartsTest, anAnswerAfterALineThatStartsTheQuestShouldNotCountAsAnotherStart)
    {
        const ESM::Dialogue dialogue = topic("work",
            {
                line("ask", "fargoth", "Journal MS_FargothRing 10\nChoice \"Yes\" 1"),
                line("yes", "fargoth", "Journal MS_FargothRing 20", { choiceIs(1) }),
            });
        const std::vector<Start> starts = startsIn(dialogue, noFaction);
        ASSERT_EQ(starts.size(), 1u);
        EXPECT_EQ(starts[0].mLines, std::vector<ESM::RefId>{ id("ask") });
    }

    TEST(MWGuiQuestStartsTest, aLineForAFactionShouldBeSaidByItsMembersOfTheRank)
    {
        ESM::DialInfo writ = line("writ", "", "Journal MT_WritBaladas 10");
        writ.mFaction = id("Morag Tong");
        writ.mData.mRank = 3;
        const std::vector<Start> starts = startsIn(topic("contracts", { writ }), noFaction);
        ASSERT_EQ(starts.size(), 1u);
        EXPECT_TRUE(starts[0].mSpeaker.empty());
        EXPECT_EQ(starts[0].mFaction, id("morag tong"));
        EXPECT_EQ(starts[0].mRank, 3);
    }

    TEST(MWGuiQuestStartsTest, aLineNoParticularPersonSaysShouldBeLeftOut)
    {
        ESM::DialInfo slave = line("slave", "", "Journal IC13_Slave 10");
        slave.mClass = id("Slave");
        EXPECT_TRUE(startsIn(topic("smuggling raw ebony", { slave }), noFaction).empty());
    }

    TEST(MWGuiQuestStartsTest, aGreetingThatJoinsTheSpeakersFactionShouldBeAStart)
    {
        const auto ownFaction
            = [](const ESM::RefId& speaker) { return speaker == id("nileno dorvayn") ? id("Hlaalu") : ESM::RefId(); };
        const std::vector<Start> starts = startsIn(
            topic("Greeting 5", { line("hello", "nileno dorvayn", "PCJoinFaction") }, ESM::Dialogue::Greeting),
            ownFaction);
        ASSERT_EQ(starts.size(), 1u);
        EXPECT_TRUE(starts[0].mQuest.empty());
        EXPECT_EQ(starts[0].mJoins, id("hlaalu"));
        EXPECT_TRUE(starts[0].mGreeting);
    }

    TEST(MWGuiQuestStartsTest, journalTopicsShouldHaveNoStarts)
    {
        EXPECT_TRUE(startsIn(
            topic("MS_FargothRing", { line("1", "fargoth", "Journal MS_FargothRing 10") }, ESM::Dialogue::Journal),
            noFaction)
                .empty());
    }

    TEST(MWGuiQuestStartsTest, aPersonWithinACellAcrossTheGroundShouldBeNearby)
    {
        const osg::Vec3f player(0, 0, 0);
        EXPECT_TRUE(isNearby(player, osg::Vec3f(8000, 1000, 0), std::nullopt));
        EXPECT_TRUE(isNearby(player, osg::Vec3f(100, 100, 5000), std::nullopt));
        EXPECT_FALSE(isNearby(player, osg::Vec3f(6000, 6000, 0), std::nullopt));
    }

    TEST(MWGuiQuestStartsTest, withoutAWayOutdoorsAPersonWithinTwoDoorsShouldBeNearby)
    {
        EXPECT_TRUE(isNearby(std::nullopt, std::nullopt, 2));
        EXPECT_TRUE(isNearby(osg::Vec3f(0, 0, 0), std::nullopt, 0));
        EXPECT_FALSE(isNearby(std::nullopt, osg::Vec3f(0, 0, 0), 3));
        EXPECT_FALSE(isNearby(std::nullopt, std::nullopt, std::nullopt));
    }
}
