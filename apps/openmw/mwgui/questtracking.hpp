#ifndef OPENMW_MWGUI_QUESTTRACKING_H
#define OPENMW_MWGUI_QUESTTRACKING_H

#include <set>
#include <string>
#include <string_view>

#include <components/misc/strings/lower.hpp>

namespace MWGui::QuestTracking
{
    /// Which quests count as finished. The journal shows the quests that share a name as one quest, and that quest is
    /// finished when any of them is, as in the journal book. Some quests share a name with a side request that never
    /// finishes, such as Corprus Cure and Uupse Fyr's request for a drum, so those count as finished with the rest.
    /// A quest without a name stands alone.
    class FinishedNames
    {
    public:
        /// Adds a quest in the journal.
        void add(std::string_view name, bool finished)
        {
            if (finished && !name.empty())
                mNames.insert(Misc::StringUtils::lowerCase(name));
        }

        /// Whether a quest with this name counts as finished.
        bool isFinished(std::string_view name, bool finished) const
        {
            return finished || (!name.empty() && mNames.contains(Misc::StringUtils::lowerCase(name)));
        }

    private:
        std::set<std::string> mNames;
    };

    /// What decides whether a quest that has just appeared in the journal is tracked.
    struct NewQuest
    {
        /// The quest has no name, and nothing in the game's data finishes it, such as a faction's rules. The journal
        /// shows it as a note.
        bool mNote = false;
        /// The journal already has a quest with the same name, which it shows as one quest with this one, such as an
        /// earlier step of the same story. That quest is unfinished, or was tracked until it finished just now.
        bool mContinuesQuest = false;
        /// That earlier quest was tracked.
        bool mQuestTracked = false;
    };

    /// Whether a quest can be tracked. The journal must show it, so the player can see what its markers are for and
    /// stop tracking it. The journal shows a quest once it has an entry. A script can move a quest to a stage that has
    /// no entry, such as the rock in the Maar Gan shrine, which starts the Temple's pilgrimage at a stage without one.
    /// A finished quest has no markers.
    inline bool isTrackable(bool hasEntries, bool finished)
    {
        return hasEntries && !finished;
    }

    /// Whether the map shows a quest's markers when it shows every quest's, rather than only the tracked quests'. It
    /// shows those the player could track, except the ones the player archived in the journal. Notes have no markers.
    inline bool showsWithAllQuests(bool hasEntries, bool finished, bool note, bool archived)
    {
        return isTrackable(hasEntries, finished) && !note && !archived;
    }

    /// Whether a quest that has just appeared in the journal is tracked. Notes never are. A new step of a quest the
    /// journal already has follows that quest, tracked or not. A brand new quest is tracked when automatic tracking is
    /// on. Quests that move on to a later stage keep whatever the player chose.
    inline bool tracksNewQuest(const NewQuest& quest, bool autoTrack)
    {
        if (quest.mNote)
            return false;
        if (quest.mContinuesQuest)
            return quest.mQuestTracked;
        return autoTrack;
    }
}

#endif
