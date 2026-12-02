#ifndef OPENMW_MWGUI_QUESTCOMPLETION_H
#define OPENMW_MWGUI_QUESTCOMPLETION_H

#include <string>
#include <vector>

namespace MWGui::QuestCompletion
{
    /// A journal quest that has an entry that finishes it, with the player's progress.
    struct Quest
    {
        std::string mId;
        /// The name the journal shows. Quests with the same name count as one, as the journal shows them as one, such
        /// as the steps of a quest that each have their own ID.
        std::string mName;
        bool mStarted = false;
        bool mFinished = false;
    };

    /// A group of quests, matched by the start of their IDs, ignoring case. Questlines use a key for their name in the
    /// Interface localisation context, and choices a name for their branch.
    struct Match
    {
        std::string mName;
        std::vector<std::string> mIdPrefixes;
    };

    /// Questlines a playthrough can only do one of, such as the Great Houses.
    struct Choice
    {
        std::string mName;
        std::vector<Match> mBranches;
    };

    /// What questcompletion.yaml says: the questlines the breakdown lists, in order, and the choices.
    struct Data
    {
        std::vector<Match> mLines;
        std::vector<Choice> mChoices;
    };

    /// Reads questcompletion.yaml. A problem with an entry is added to problems, and the entry is left out.
    Data parse(const std::string& text, std::vector<std::string>& problems);

    struct Line
    {
        /// The questline's key, or empty for the quests no questline matches, such as a mod's.
        std::string mKey;
        int mFinished = 0;
        int mTotal = 0;
        /// The IDs of the quests that count and that the player hasn't started, for finding someone who would start
        /// one.
        std::vector<std::string> mNotStarted;
    };

    struct Result
    {
        int mFinished = 0;
        int mTotal = 0;
        /// The questlines with quests that count, in the data's order, and then the quests no questline matches.
        std::vector<Line> mLines;
    };

    /// How many of the quests the player could do in this playthrough are finished. Quests with the same name count
    /// once, finished when any of them is. Of each choice, only one branch counts: the one with the most quests the
    /// player started, or, before the player starts any, the one with the most quests. A quest the player started
    /// always counts, such as another Great House's quest that anyone can do.
    Result compute(const std::vector<Quest>& quests, const Data& data);

    /// The whole percentage of the quests that are finished, rounded down, so it is only 100 when all are.
    int percent(int finished, int total);
}

#endif
