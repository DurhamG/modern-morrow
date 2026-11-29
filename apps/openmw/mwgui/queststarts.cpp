#include "queststarts.hpp"

#include <algorithm>
#include <optional>
#include <set>
#include <variant>

#include <osg/Vec2f>

#include <components/esm3/loadnpc.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/misc/strings/lower.hpp>

#include "../mwdialogue/lockouts.hpp"

#include "../mwworld/esmstore.hpp"

#include "questtargets.hpp"
#include "topiclearning.hpp"

namespace MWGui::QuestStarts
{
    namespace
    {
        // The answer a line is, from its condition on the player's choice, if it has one.
        std::optional<int> answerNumber(const ESM::DialInfo& line)
        {
            for (const ESM::DialogueCondition& condition : line.mSelects)
                if (condition.mFunction == ESM::DialogueCondition::Function_Choice)
                    return std::visit([](auto value) { return static_cast<int>(value); }, condition.mValue);
            return std::nullopt;
        }

        // The factions whose rank a script raises with PCRaiseRank, or an empty ID for the speaker's faction. A player
        // who isn't a member joins at the lowest rank, which is how the Fighters Guild takes new members.
        std::vector<ESM::RefId> ranksRaised(std::string_view script)
        {
            constexpr std::string_view command = "pcraiserank";
            std::vector<ESM::RefId> factions;
            std::size_t start = 0;
            while (start < script.size())
            {
                std::size_t end = script.find_first_of("\r\n", start);
                if (end == std::string_view::npos)
                    end = script.size();
                std::string_view text = script.substr(start, end - start);
                start = end + 1;
                text = text.substr(0, text.find(';'));
                if (const std::size_t arrow = text.find("->"); arrow != std::string_view::npos)
                    text = text.substr(arrow + 2);
                const std::size_t first = text.find_first_not_of(" \t");
                if (first == std::string_view::npos)
                    continue;
                text = text.substr(first);
                if (!Misc::StringUtils::ciStartsWith(text, command))
                    continue;
                std::string_view argument = text.substr(command.size());
                if (!argument.empty() && std::string_view(" \t,\"").find(argument.front()) == std::string_view::npos)
                    continue;
                const std::size_t from = argument.find_first_not_of(" \t,\"");
                if (from == std::string_view::npos)
                {
                    factions.push_back(ESM::RefId());
                    continue;
                }
                argument = argument.substr(from);
                factions.push_back(ESM::RefId::stringRefId(argument.substr(0, argument.find_first_of("\""))));
            }
            return factions;
        }

        void addOnce(std::vector<ESM::RefId>& ids, const ESM::RefId& id)
        {
            if (!id.empty() && std::find(ids.begin(), ids.end(), id) == ids.end())
                ids.push_back(id);
        }
    }

    std::vector<std::pair<ESM::RefId, int>> questsStarted(const ESM::DialInfo& line)
    {
        std::vector<std::pair<ESM::RefId, int>> quests;
        for (const auto& [quest, stage] : QuestTargets::journalChanges(line.mResultScript))
        {
            if (stage <= 0 || !QuestTargets::allowsStage(line.mSelects, quest, 0))
                continue;
            const auto known
                = std::find_if(quests.begin(), quests.end(), [&](const auto& entry) { return entry.first == quest; });
            if (known == quests.end())
                quests.emplace_back(quest, stage);
            else
                known->second = std::max(known->second, stage);
        }
        return quests;
    }

    bool isNote(int stage, const std::vector<int>& journalStages)
    {
        return std::none_of(journalStages.begin(), journalStages.end(), [&](int entry) { return entry > stage; });
    }

    std::vector<ESM::RefId> factionsJoined(const ESM::DialInfo& line, const ESM::RefId& speakerFaction)
    {
        std::vector<ESM::RefId> factions;
        std::vector<ESM::RefId> joined = MWDialogue::Lockouts::readEffects(line.mResultScript).mJoins;
        const std::vector<ESM::RefId> raised = ranksRaised(line.mResultScript);
        joined.insert(joined.end(), raised.begin(), raised.end());
        for (const ESM::RefId& faction : joined)
        {
            if (!faction.empty())
                addOnce(factions, faction);
            else
                addOnce(factions, line.mFaction.empty() ? speakerFaction : line.mFaction);
        }
        return factions;
    }

    std::vector<const ESM::DialInfo*> askingLines(const std::vector<ESM::DialInfo>& lines, const ESM::DialInfo& answer)
    {
        std::vector<const ESM::DialInfo*> asking;
        const std::optional<int> number = answerNumber(answer);
        if (!number)
            return asking;
        const auto compatible
            = [](const ESM::RefId& l, const ESM::RefId& r) { return l.empty() || r.empty() || l == r; };
        for (const ESM::DialInfo& line : lines)
        {
            if (line.mId == answer.mId || !compatible(line.mActor, answer.mActor)
                || !compatible(line.mFaction, answer.mFaction))
                continue;
            const std::vector<int> offered = QuestTargets::choicesOffered(line.mResultScript);
            if (std::find(offered.begin(), offered.end(), *number) != offered.end())
                asking.push_back(&line);
        }
        return asking;
    }

    bool isNearby(const std::optional<osg::Vec3f>& player, const std::optional<osg::Vec3f>& person,
        std::optional<std::size_t> doorsBetween)
    {
        if (player && person)
        {
            const osg::Vec2f across(person->x() - player->x(), person->y() - player->y());
            return across.length2() <= sNearby * sNearby;
        }
        return doorsBetween && *doorsBetween <= 2;
    }

    std::vector<Start> startsIn(
        const ESM::Dialogue& dialogue, const std::function<ESM::RefId(const ESM::RefId&)>& speakerFaction)
    {
        std::vector<Start> starts;
        if (dialogue.mType != ESM::Dialogue::Topic && dialogue.mType != ESM::Dialogue::Greeting)
            return starts;
        const std::vector<ESM::DialInfo> lines(dialogue.mInfo.begin(), dialogue.mInfo.end());
        // An answer gets the conditions and the speaker of the lines that ask its question, so an answer that only
        // comes once a quest has started doesn't count as starting it.
        const std::vector<ESM::DialInfo> withAsking = QuestTargets::withOfferingConditions(lines);
        for (std::size_t i = 0; i < lines.size(); ++i)
        {
            const ESM::DialInfo& line = withAsking[i];
            if (line.mActor.empty() && line.mFaction.empty())
                continue;
            const std::vector<std::pair<ESM::RefId, int>> quests = questsStarted(line);
            const std::vector<ESM::RefId> joins
                = factionsJoined(line, line.mActor.empty() ? ESM::RefId() : speakerFaction(line.mActor));
            if (quests.empty() && joins.empty())
                continue;
            Start start;
            start.mDialogue = dialogue.mId;
            start.mGreeting = dialogue.mType == ESM::Dialogue::Greeting;
            if (answerNumber(lines[i]))
            {
                for (const ESM::DialInfo* asking : askingLines(lines, lines[i]))
                    start.mLines.push_back(asking->mId);
                if (start.mLines.empty())
                    continue;
            }
            else
                start.mLines.push_back(lines[i].mId);
            start.mSpeaker = line.mActor;
            if (line.mActor.empty())
            {
                start.mFaction = line.mFaction;
                start.mRank = line.mData.mRank;
            }
            for (const auto& [quest, stage] : quests)
            {
                start.mQuest = quest;
                start.mStage = stage;
                starts.push_back(start);
            }
            start.mQuest = ESM::RefId();
            start.mStage = 0;
            for (const ESM::RefId& faction : joins)
            {
                start.mJoins = faction;
                starts.push_back(start);
            }
        }
        return starts;
    }

    void Index::addStarts(std::vector<Start> starts)
    {
        mStarts.insert(mStarts.end(), std::make_move_iterator(starts.begin()), std::make_move_iterator(starts.end()));
    }

    void Index::addMention(const std::string& topic, Mention mention)
    {
        mMentions[Misc::StringUtils::lowerCase(topic)].push_back(std::move(mention));
    }

    const std::vector<Mention>& Index::mentionsOf(std::string_view topic) const
    {
        static const std::vector<Mention> none;
        const auto it = mMentions.find(Misc::StringUtils::lowerCase(topic));
        return it == mMentions.end() ? none : it->second;
    }

    Index Index::build(const MWWorld::ESMStore& store)
    {
        Index index;
        const auto speakerFaction = [&](const ESM::RefId& speaker) {
            const ESM::NPC* npc = store.get<ESM::NPC>().search(speaker);
            return npc != nullptr ? npc->mFaction : ESM::RefId();
        };
        const MWWorld::Store<ESM::Dialogue>& dialogues = store.get<ESM::Dialogue>();
        std::unordered_map<ESM::RefId, std::vector<int>> journalStages;
        for (const ESM::Dialogue& dialogue : dialogues)
            if (dialogue.mType == ESM::Dialogue::Journal)
                for (const ESM::DialInfo& entry : dialogue.mInfo)
                    journalStages[dialogue.mId].push_back(entry.mData.mJournalIndex);
        for (const ESM::Dialogue& dialogue : dialogues)
        {
            std::vector<Start> starts = startsIn(dialogue, speakerFaction);
            std::erase_if(starts, [&](const Start& start) {
                if (start.mQuest.empty())
                    return false;
                const auto stages = journalStages.find(start.mQuest);
                return isNote(start.mStage, stages == journalStages.end() ? std::vector<int>() : stages->second);
            });
            index.addStarts(std::move(starts));
        }

        // The lines that bring up the starts' topics. Greetings need no topic, so need no lines.
        TopicLearning learning;
        std::set<ESM::RefId> topics;
        for (const Start& start : index.mStarts)
            if (!start.mGreeting && topics.insert(start.mDialogue).second)
                learning.addTopic(dialogues.find(start.mDialogue)->mStringId);
        for (const ESM::Dialogue& dialogue : dialogues)
        {
            if (dialogue.mType != ESM::Dialogue::Topic && dialogue.mType != ESM::Dialogue::Greeting)
                continue;
            for (const ESM::DialInfo& line : dialogue.mInfo)
                for (const std::string& topic : learning.namedTopics(line.mResponse, line.mResultScript))
                    index.addMention(
                        topic, Mention{ dialogue.mId, line.mId, dialogue.mType == ESM::Dialogue::Greeting });
        }
        return index;
    }
}
