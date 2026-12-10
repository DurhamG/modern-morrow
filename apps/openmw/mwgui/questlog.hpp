#ifndef MWGUI_QUESTLOG_H
#define MWGUI_QUESTLOG_H

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <components/esm/refid.hpp>

namespace MWDialogue
{
    struct StampedJournalEntry;
}

namespace MWGui
{
    /// The quests in the player's journal, as the controller journal screen lists them. Quests that share a name are
    /// one quest, as in the journal book.
    namespace QuestLog
    {
        struct Quest
        {
            std::string mName;
            // What tells the quest apart from every other quest in the journal: its name in lower case, or for a quest
            // with no name, its ID. Notes made up their names from their text, so two notes can share a name.
            std::string mKey;
            // How many bytes at the end of the name tell it apart from another quest's name that starts the same way.
            // A list that has to shorten the name keeps them. See distinctUntitledNames.
            std::size_t mNameKept = 0;
            bool mFinished = false;
            // Whether this is a note rather than a quest: a journal ID with no quest name, and no entry in the game's
            // data that finishes it, such as a faction's rules or a gift. The list names it from its first entry.
            bool mNote = false;
            // Whether the player pinned the quest to the top of the journal
            bool mPinned = false;
            // Whether the player moved the quest to the Archived group at the bottom of the journal
            bool mArchived = false;
            // The IDs of the game's quests that share the name
            std::vector<ESM::RefId> mIds;
            // The quest's journal entries, oldest first
            std::vector<const MWDialogue::StampedJournalEntry*> mEntries;
            // Where the quest's newest entry is in the journal. A higher number is more recent.
            std::size_t mLastActivity = 0;
            // Who gave the quest and which faction it is for. Either can be empty.
            ESM::RefId mGiver;
            ESM::RefId mFaction;
            // Where the quest started, such as "Balmora, Guild of Fighters", and the town or region that place is in,
            // such as "Balmora". Both are empty when the game can't tell.
            std::string mPlace;
            std::string mTown;
        };

        /// The quests the player has started, with the most recent activity first.
        ///
        /// Journal entries added since the game started recording it know who the player was talking to and where
        /// the player was. For older entries, the quest giver is the person whose conversation sets the quest's
        /// earliest stage, and the place is where that person stands.
        std::vector<Quest> collect();

        /// Whether a journal ID is a note rather than a quest. A note has no quest name, and has no entry that
        /// finishes it in the game's data, so as a quest it would stay in progress forever. Most have a single entry,
        /// such as a faction's rules.
        bool isNote(const ESM::RefId& id, std::string_view questName);

        /// Pins the quest to the top of the journal, or unpins it, with all the IDs that share its name. Pinning a
        /// quest takes it out of the archive.
        void setPinned(Quest& quest, bool pinned);

        /// Moves the quest to the Archived group at the bottom of the journal, or back out of it, with all the IDs
        /// that share its name. Archiving a quest unpins it.
        void setArchived(Quest& quest, bool archived);

        std::string giverName(const Quest& quest);
        std::string factionName(const Quest& quest);

        /// The tabs of the controller journal's list.
        enum class Tab
        {
            Recent,
            Places,
            Factions,
            Notes,
        };

        /// A line in the list: a group header, or an index into the tab's order of quests.
        struct Row
        {
            std::string mHeader;
            int mEntry = -1;
        };

        /// The group a quest goes under on a tab, as a caption with localisation tags, such as
        /// "#{Interface:JournalFinished}" or a town's name.
        std::string groupOf(const Quest& quest, Tab tab);

        /// The quests a tab lists, as indexes into the quests, in the order the list shows them.
        std::vector<int> order(const std::vector<Quest>& quests, Tab tab);

        /// The list's lines for the quests in that order, with a header at the start of each group.
        std::vector<Row> buildRows(const std::vector<Quest>& quests, const std::vector<int>& order, Tab tab);

        /// The first entry under each group header, as an index into the order.
        std::vector<int> groupStarts(const std::vector<Row>& rows);

        /// Where the quest with the selected key is in the order, or 0 when the order doesn't have it.
        int focusIndex(const std::vector<Quest>& quests, const std::vector<int>& order, std::string_view selectedKey);

        /// When the entry was added, such as "16 Last Seed (Day 1)".
        std::string timestamp(const MWDialogue::StampedJournalEntry& entry);

        /// The quest and stage of every Journal command in a result script, such as "Journal FG_RatHunt 10". The
        /// command can be run on another object, and commands after a ";" are comments.
        std::vector<std::pair<ESM::RefId, int>> journalCommands(std::string_view script);

        /// The town a place belongs to. Interiors are named after their town, such as "Balmora, Guild of Fighters"
        /// or "Mournhold Temple: Reception Area".
        std::string townOf(std::string_view place);

        /// A name for a quest that has none, from the start of its first entry's text.
        std::string untitledName(std::string text);

        /// A name made up for a quest that has none, and how many bytes at the end of it tell it apart from other
        /// names. A list that has to shorten the name keeps those bytes and shortens the start instead. It is 0 when
        /// the name can be shortened from the end as usual.
        struct UntitledName
        {
            std::string mName;
            std::size_t mKept = 0;
        };

        /// Names for quests with no name whose untitledName is the same, from their first entries' texts, so that
        /// each tells its quest apart. A name keeps the words the texts share at the start, then adds the words of
        /// its own text from the first one that differs, up to a comma or the end of the sentence. For example, notes
        /// that start "Caius says one of the Blades under his command, Nightblade Gildan, lives in Ald'ruhn" and
        /// "Caius says one of the Blades under his command, Elone the Scout, can usually be found" are named
        /// "Caius says one of the Blades under his command, Nightblade Gildan" and "..., Elone the Scout". A text
        /// whose sentence only repeats the start of another's keeps its untitledName.
        std::vector<UntitledName> distinctUntitledNames(const std::vector<std::string>& texts);

        /// Forgets what was worked out from the game's content. The game's content never changes while it runs, but
        /// each test has content of its own.
        void resetContentCache();
    }
}

#endif
