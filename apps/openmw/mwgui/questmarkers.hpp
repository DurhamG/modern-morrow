#ifndef MWGUI_QUESTMARKERS_H
#define MWGUI_QUESTMARKERS_H

#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include <osg/Vec3f>

#include <components/esm/refid.hpp>

#include "../mwworld/doorroute.hpp"
#include "../mwworld/ptr.hpp"

#include "questcorrections.hpp"
#include "queststarts.hpp"
#include "questtargets.hpp"

namespace MWWorld
{
    class Ptr;
    class WorldModel;
}

namespace MWDialogue
{
    class Filter;
}

namespace MWGui
{
    /// The quests the player tracks, and where their markers go. A brand new quest is tracked, as in Skyrim, and one
    /// that finishes stops being tracked. The tracked quests are saved with the game. The markers are worked out from
    /// the content by QuestTargets, and placed where the targets are now. See ui-rework/design/quest-markers.md.
    class QuestMarkers
    {
    public:
        struct Marker
        {
            // The quest's name, and what to do there, such as "Talk to Caius Cosades".
            ESM::RefId mQuestId;
            std::string mQuest;
            std::string mObjective;
            QuestTargets::Task mTask = QuestTargets::Task::Talk;
            // What the marker is for: the object, or nothing for a place. And the cell the target is in.
            ESM::RefId mTarget;
            ESM::RefId mTargetCell;
            // Where the marker goes, and the cell that is in. For a target in another place, the marker goes on the
            // first door of the way there.
            osg::Vec3f mPos;
            ESM::RefId mCell;
            bool mDoor = false;
            // Whether the marker is for a side step the player can take or leave. It is drawn hollow and smaller, and
            // the compass leaves it out.
            bool mOptional = false;
            // Whether the marker is for someone nearby who would start a quest, or make the player a member of a
            // faction, if the player talked to them now. It has no quest, and is drawn as a pale diamond.
            bool mNewQuest = false;
            // What names the marker when the mouse is over it or a finger taps it: the quests with a marker in the
            // same place, one per line. See QuestMarkerLabels::labels.
            std::string mLabel;
        };

        QuestMarkers();
        ~QuestMarkers();

        /// Looks at the journal for quests that moved on, and works out the markers again, a few times a second.
        void update(float dt);

        /// Looks at the journal and works out the markers now, without waiting for the next update.
        void refresh();

        /// Forgets the tracked quests, such as when a game starts or loads.
        void clear();

        bool isTracked(const ESM::RefId& quest) const;
        const std::set<ESM::RefId>& getTracked() const { return mTracked; }
        void setTracked(const std::vector<ESM::RefId>& quests, bool tracked);

        /// Tracks the quests a loaded game saved as tracked, and nothing else.
        void restoreTracked(const std::vector<ESM::RefId>& quests);

        /// The markers in the place the player is in: the targets there, and the doors on the way to the others.
        const std::vector<Marker>& getLocalMarkers() const { return mLocalMarkers; }

        /// The markers outdoors, for the world map: the targets outdoors, and the doors into the others.
        const std::vector<Marker>& getWorldMarkers() const { return mWorldMarkers; }

        /// The markers the map window draws, in the player's place and outdoors. They are the tracked quests' markers,
        /// or every quest's while the map shows them all. The compass and the HUD's map always show the tracked ones.
        const std::vector<Marker>& getMapLocalMarkers() const { return mShowAll ? mAllLocalMarkers : mLocalMarkers; }
        const std::vector<Marker>& getMapWorldMarkers() const { return mShowAll ? mAllWorldMarkers : mWorldMarkers; }

        /// Whether the map window's markers are every quest's, as if every quest the player could track were tracked.
        /// It changes nothing about which quests are tracked. The map turns it on only while it shows, since working
        /// out every quest's markers takes much longer, around a fifth of a second for a game well under way. They are
        /// worked out when it turns on, and again only when the journal, the player's place, the tracked quests or
        /// the people who would start a quest change. While the map shows, the game is paused, so they rarely do.
        void setShowAll(bool showAll);
        bool getShowAll() const { return mShowAll; }

        /// Whether a person nearby who says a line that starts a quest, or makes the player a member of a faction, is
        /// marked for it, and if not, why not.
        enum class GiverCheck
        {
            Marked,
            // The quest has started, or the player is already a member of the faction.
            Started,
            Member,
            // The person wouldn't say the line now, or say the lines that ask its question.
            NotSaid,
            // The player doesn't know the line's topic, and the person wouldn't bring it up.
            TopicUnknown,
            // The person is dead, disabled or nowhere, or is fighting.
            Gone,
            InCombat,
        };

        struct GiverReport
        {
            ESM::RefId mPerson;
            QuestStarts::Start mStart;
            GiverCheck mCheck;
        };

        /// Someone who would start one of the quests if the player talked to them now, and the quest.
        struct QuestGiver
        {
            ESM::RefId mQuest;
            MWWorld::Ptr mPerson;
        };

        /// Someone anywhere who would start one of the quests if the player talked to them now, as a new quest's marker
        /// checks, or nothing. Of several, it is the nearest to the player. The Stats screen shows it for a questline.
        /// It looks only at the people who say a line that starts one of the quests.
        std::optional<QuestGiver> findQuestGiver(const std::set<ESM::RefId>& quests);

        /// Looks for the people nearby who would start a quest again, and says for each line of theirs that starts one
        /// whether it marks them, for the harness. It looks whether or not the setting is on.
        std::vector<GiverReport> reportGivers();

        /// The number the markers have been worked out, so a map knows when to draw them again.
        unsigned int getGeneration() const { return mGeneration; }

    private:
        // A target of an objective, where it is now.
        struct Target
        {
            QuestTargets::Task mTask;
            // The object, or nothing for a place.
            ESM::RefId mId;
            std::string mName;
            osg::Vec3f mPos;
            ESM::RefId mCell;
            bool mOptional = false;
        };

        // Looks at the journal for quests that moved on, and returns whether any did.
        bool pollJournal();
        void computeMarkers();
        void buildIndex();
        // The routes through doors between places, worked out once each.
        const MWWorld::DoorRoutes& routes() const;
        // Finds the people near the player who would start a quest, or make the player a member of a faction, if the
        // player talked to them now.
        void findGivers(std::vector<GiverReport>* report = nullptr);
        // Finds the lines that start quests or join factions, and the people who say them, once.
        void prepareStarts();
        // Whether a person would say a start's line now, if they liked the player enough, and the player can ask about
        // its topic: the player knows it, or the person brings it up. The filter is the person's, and the greeting is
        // the one they would say, once it has been looked for.
        GiverCheck wouldStart(const MWDialogue::Filter& filter, std::optional<const ESM::DialInfo*>& greeting,
            const QuestStarts::Start& start) const;
        // Where a place is outdoors: the position itself outdoors, or else the door outside that leads into the place,
        // or nothing when no door leads there from outdoors.
        std::optional<osg::Vec3f> placeOutdoors(const ESM::RefId& cell, const osg::Vec3f& pos) const;
        void addTargets(const ESM::RefId& quest, int stage, std::vector<Target>& targets);
        // How far the player's quests have got, for the corrections' targets.
        static QuestCorrections::Progress questProgress();
        // Adds where an objective's targets are now. Returns whether there were any.
        bool addObjectiveTargets(
            const QuestTargets::Way& way, const QuestTargets::Objective& objective, std::vector<Target>& targets);
        // Whether a way needs someone to talk to who is dead or gone, or an item that the player doesn't carry and that
        // can't be found anywhere.
        bool isOutOfReach(const QuestTargets::Way& way);
        std::vector<MWWorld::Ptr> findPlaced(const ESM::RefId& id) const;
        // The faction member, of the rank the objective needs, whom the player can reach through the fewest doors.
        std::vector<MWWorld::Ptr> nearestMember(const QuestTargets::Objective& objective) const;
        // Where a cell is: inside the door the player comes in through, or the middle of an exterior cell of that name.
        std::optional<Target> placeOfCell(const ESM::RefId& cell, QuestTargets::Task task) const;

        std::optional<QuestTargets::Index> mIndex;
        mutable std::optional<MWWorld::DoorRoutes> mRoutes;
        QuestCorrections::Corrections mCorrections;
        std::optional<QuestStarts::Index> mStarts;
        // The greetings, in the order the game looks through them.
        std::vector<const ESM::Dialogue*> mGreetings;
        // The door outside that leads towards each place the player can reach from outdoors.
        std::unordered_map<ESM::RefId, const MWWorld::DoorLink*> mFirstDoors;
        // Someone who says a line that starts a quest or joins a faction: where the content places them, and roughly
        // where that is outdoors, the middle of their exterior cell or the door outside, to rule out the people far
        // away quickly.
        struct Candidate
        {
            ESM::RefId mPerson;
            ESM::RefId mCell;
            std::optional<osg::Vec3f> mOutdoors;
            bool mExterior = false;
            std::vector<const QuestStarts::Start*> mStarts;
        };
        std::vector<Candidate> mCandidates;
        // A candidate in the world: in the cell the content places them in, or wherever a script moved them.
        MWWorld::Ptr findPerson(MWWorld::WorldModel& worldModel, const Candidate& candidate) const;
        // The people found by findGivers, and how long since they were looked for.
        std::vector<Target> mGivers;
        float mGiverTimer = 0.f;
        std::set<ESM::RefId> mTracked;
        // Each quest's stage when the journal was last looked at, to see which quests moved on.
        std::map<ESM::RefId, int> mStages;
        // The quests the journal showed when it was last looked at, to see which ones have just appeared in it.
        std::set<ESM::RefId> mInJournal;
        bool mJournalSeen = false;
        // Whether the tracked quests came from a loaded save, rather than from tracking the newest quest.
        bool mTrackedRestored = false;
        float mTimer = 0.f;
        ESM::RefId mLastPlayerCell;
        std::vector<Marker> mLocalMarkers;
        std::vector<Marker> mWorldMarkers;
        bool mShowAll = false;
        // Whether every quest's markers need working out again on the next update.
        bool mAllStale = true;
        std::vector<Marker> mAllLocalMarkers;
        std::vector<Marker> mAllWorldMarkers;
        unsigned int mGeneration = 0;
    };
}

#endif
