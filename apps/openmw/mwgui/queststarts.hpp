#ifndef MWGUI_QUESTSTARTS_H
#define MWGUI_QUESTSTARTS_H

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <osg/Vec3f>

#include <components/esm/refid.hpp>
#include <components/esm3/loaddial.hpp>
#include <components/esm3/loadinfo.hpp>

namespace MWWorld
{
    class ESMStore;
}

namespace MWGui
{
    /// Finds the lines of dialogue that start a quest, or that make the player a member of a faction, so the people
    /// who say them can be marked. See ui-rework/design/new-quest-markers.md.
    namespace QuestStarts
    {
        /// A line of dialogue that starts a quest or makes the player a member of a faction.
        struct Start
        {
            // The quest the line starts, and the stage it starts it at, or nothing for a line that makes the player a
            // member of a faction.
            ESM::RefId mQuest;
            int mStage = 0;
            // The faction the line makes the player a member of, or nothing for a line that starts a quest.
            ESM::RefId mJoins;
            // The topic or greeting the line is in, and whether it is a greeting.
            ESM::RefId mDialogue;
            bool mGreeting = false;
            // The lines the person must say for the player to hear it: the line itself, or, for an answer to a
            // question, the lines that ask the question.
            std::vector<ESM::RefId> mLines;
            // Who says it: one person, or else anyone in a faction of a rank or higher.
            ESM::RefId mSpeaker;
            ESM::RefId mFaction;
            int mRank = -1;
        };

        /// A line of dialogue that names a topic or adds it, so the player can learn the topic by hearing it.
        struct Mention
        {
            ESM::RefId mDialogue;
            ESM::RefId mLine;
            bool mGreeting = false;
        };

        /// The quests a line starts, and the stage it starts each at: those whose stage its result sets, while its
        /// conditions allow the quest not to have started. A line that sets a quest's stage more than once starts it at
        /// the highest.
        std::vector<std::pair<ESM::RefId, int>> questsStarted(const ESM::DialInfo& line);

        /// Whether a quest that starts at a stage is only a note, rather than something to do: its journal has no
        /// entry after that stage. Such as the rules of the Blades, which Elone tells the player, or a book someone
        /// hands over. journalStages are the stages of the quest's journal entries.
        bool isNote(int stage, const std::vector<int>& journalStages);

        /// The factions a line makes the player a member of, with PCJoinFaction or PCRaiseRank. Raising the rank of a
        /// player who isn't a member makes them one, which is how the Fighters Guild takes new members. A command with
        /// no faction means the speaker's: the line's faction, or else the speaker's own faction, given here.
        std::vector<ESM::RefId> factionsJoined(const ESM::DialInfo& line, const ESM::RefId& speakerFaction);

        /// The lines of a topic that ask the question an answer answers, in order, or nothing for a line that isn't an
        /// answer. A line that names a different speaker or faction from the answer can't ask it.
        std::vector<const ESM::DialInfo*> askingLines(
            const std::vector<ESM::DialInfo>& lines, const ESM::DialInfo& answer);

        /// How far from the player a person who starts a quest is marked: one cell, which covers most of Balmora from
        /// its middle.
        constexpr float sNearby = 8192.f;

        /// Whether a person is near enough to the player to mark. Each place is outdoors: the player's or the person's
        /// own place there, or else the door outside of the place they are in, and only the distance across the
        /// ground counts. Where either has no way outdoors, such as in Mournhold, the person is near when the route
        /// between them goes through two doors or fewer.
        bool isNearby(const std::optional<osg::Vec3f>& player, const std::optional<osg::Vec3f>& person,
            std::optional<std::size_t> doorsBetween);

        /// The starts in one topic or greeting. A line that no particular person or faction says, such as a line for
        /// anyone of a class, is left out. speakerFaction gives a person's own faction.
        std::vector<Start> startsIn(
            const ESM::Dialogue& dialogue, const std::function<ESM::RefId(const ESM::RefId&)>& speakerFaction);

        /// The starts in the content, and the lines that bring up their topics. Starts of quests that are only notes
        /// are left out.
        class Index
        {
        public:
            void addStarts(std::vector<Start> starts);
            void addMention(const std::string& topic, Mention mention);

            const std::vector<Start>& starts() const { return mStarts; }

            /// The lines that name a topic or add it, by the topic's name in any case.
            const std::vector<Mention>& mentionsOf(std::string_view topic) const;

            /// Builds the index from every topic and greeting in the content.
            static Index build(const MWWorld::ESMStore& store);

        private:
            std::vector<Start> mStarts;
            // By the topic's name in lowercase.
            std::unordered_map<std::string, std::vector<Mention>> mMentions;
        };
    }
}

#endif
