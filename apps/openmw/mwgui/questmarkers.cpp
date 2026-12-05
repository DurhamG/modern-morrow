#include "questmarkers.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <optional>
#include <set>
#include <span>

#include <MyGUI_LanguageManager.h>

#include <components/debug/debuglog.hpp>
#include <components/esm/util.hpp>
#include <components/esm3/loadcell.hpp>
#include <components/esm3/loadcrea.hpp>
#include <components/esm3/loadland.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/settings/values.hpp>

#include "../mwbase/dialoguemanager.hpp"
#include "../mwbase/environment.hpp"
#include "../mwbase/journal.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwdialogue/filter.hpp"
#include "../mwdialogue/quest.hpp"

#include "../mwmechanics/aisequence.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwmechanics/npcstats.hpp"

#include "../mwscript/locals.hpp"

#include "../mwworld/cellstore.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/containerstore.hpp"
#include "../mwworld/doorroute.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/manualref.hpp"
#include "../mwworld/worldmodel.hpp"

#include "questlog.hpp"
#include "questmarkerlabels.hpp"
#include "questtracking.hpp"

namespace MWGui
{
    namespace
    {
        // How often the journal is looked at, and the markers worked out again, in seconds.
        constexpr float sUpdateInterval = 0.5f;

        // How often the people who would start a quest are looked for, in seconds. They are looked for at once when
        // the player goes through a door or a quest moves on.
        constexpr float sGiverInterval = 2.f;

        // An object placed more often than this is too common to mark, such as a common ingredient.
        constexpr int sMaxPlacements = 8;

        // An exterior cell, for routes that start outdoors.
        const ESM::RefId sOutdoors = ESM::RefId::esm3ExteriorCell(0, 0);

        QuestTracking::FinishedNames finishedNames(const MWBase::Journal& journal)
        {
            QuestTracking::FinishedNames names;
            for (const auto& [id, quest] : journal.getQuests())
                names.add(quest.getName(), quest.isFinished());
            return names;
        }

        bool isPresent(const MWWorld::Ptr& ptr)
        {
            return ptr.getRefData().isEnabled() && ptr.getCellRef().getCount() > 0;
        }

        bool isDead(const MWWorld::Ptr& ptr)
        {
            return ptr.getClass().isActor() && ptr.getClass().getCreatureStats(ptr).isDead();
        }

        bool isAlive(const MWWorld::Ptr& ptr)
        {
            return isPresent(ptr) && !isDead(ptr);
        }

        std::string objectiveText(QuestTargets::Task task, std::string_view name)
        {
            switch (task)
            {
                case QuestTargets::Task::Talk:
                    return "#{Interface:QuestTalk} " + std::string(name);
                case QuestTargets::Task::Kill:
                    return "#{Interface:QuestKill} " + std::string(name);
                case QuestTargets::Task::Fetch:
                    return "#{Interface:QuestFetch} " + std::string(name);
                case QuestTargets::Task::Visit:
                    return "#{Interface:QuestVisit} " + std::string(name);
            }
            return std::string(name);
        }
    }

    QuestMarkers::QuestMarkers() = default;

    QuestMarkers::~QuestMarkers() = default;

    void QuestMarkers::clear()
    {
        mTracked.clear();
        mTrackedRestored = false;
        mStages.clear();
        mInJournal.clear();
        mJournalSeen = false;
        mLocalMarkers.clear();
        mWorldMarkers.clear();
        mAllLocalMarkers.clear();
        mAllWorldMarkers.clear();
        mAllStale = true;
        mLastPlayerCell = ESM::RefId();
        mTimer = 0.f;
        mGivers.clear();
        mGiverTimer = sGiverInterval;
        ++mGeneration;
    }

    bool QuestMarkers::isTracked(const ESM::RefId& quest) const
    {
        return mTracked.contains(quest);
    }

    void QuestMarkers::setTracked(const std::vector<ESM::RefId>& quests, bool tracked)
    {
        for (const ESM::RefId& quest : quests)
        {
            if (tracked)
                mTracked.insert(quest);
            else
                mTracked.erase(quest);
        }
        mTimer = sUpdateInterval;
        mAllStale = true;
    }

    void QuestMarkers::restoreTracked(const std::vector<ESM::RefId>& quests)
    {
        mTracked = std::set<ESM::RefId>(quests.begin(), quests.end());
        mTrackedRestored = true;
        mAllStale = true;
        mTimer = sUpdateInterval;
    }

    void QuestMarkers::update(float dt)
    {
        MWBase::World* world = MWBase::Environment::get().getWorld();
        const MWWorld::Ptr player = world->getPlayerPtr();
        if (player.isEmpty() || player.getCell() == nullptr)
            return;
        // Going through a door moves the markers to the new place's doors at once.
        const ESM::RefId playerCell = player.getCell()->getCell()->getId();
        if (playerCell != mLastPlayerCell)
        {
            mLastPlayerCell = playerCell;
            mTimer = sUpdateInterval;
            mGiverTimer = sGiverInterval;
            mAllStale = true;
        }
        mTimer += dt;
        mGiverTimer += dt;
        if (mTimer < sUpdateInterval)
            return;
        mTimer = 0.f;
        if (pollJournal())
        {
            mGiverTimer = sGiverInterval;
            mAllStale = true;
        }
        if (mGiverTimer >= sGiverInterval)
        {
            mGiverTimer = 0.f;
            const std::vector<Target> before = mGivers;
            findGivers();
            const auto sameGiver
                = [](const Target& l, const Target& r) { return l.mId == r.mId && (l.mPos - r.mPos).length2() < 1.f; };
            if (!std::equal(before.begin(), before.end(), mGivers.begin(), mGivers.end(), sameGiver))
                mAllStale = true;
        }
        computeMarkers();
    }

    void QuestMarkers::refresh()
    {
        const MWWorld::Ptr player = MWBase::Environment::get().getWorld()->getPlayerPtr();
        if (player.isEmpty() || player.getCell() == nullptr)
            return;
        mLastPlayerCell = player.getCell()->getCell()->getId();
        mTimer = 0.f;
        mGiverTimer = 0.f;
        mAllStale = true;
        pollJournal();
        findGivers();
        computeMarkers();
    }

    bool QuestMarkers::pollJournal()
    {
        bool anyMoved = false;
        MWBase::Journal* journal = MWBase::Environment::get().getJournal();
        const bool autoTrack = Settings::gui().mQuestMarkersAutoTrack;
        // A new quest that shares its name with one the journal already has follows that quest's tracking. That quest
        // may finish, and stop being tracked, just as the new one starts.
        const std::set<ESM::RefId> trackedBefore = mTracked;
        const QuestTracking::FinishedNames finished = finishedNames(*journal);
        for (const auto& [id, quest] : journal->getQuests())
        {
            const int stage = quest.getIndex();
            const auto [it, isNewStage] = mStages.try_emplace(id, stage);
            anyMoved |= isNewStage || it->second != stage;
            it->second = stage;
            // The journal shows a quest from its first entry. A quest a script moved to a stage without an entry
            // appears later, when it gets one.
            const bool hasEntries = quest.begin() != quest.end();
            const bool appeared = hasEntries && mInJournal.insert(id).second;
            if (!QuestTracking::isTrackable(hasEntries, finished.isFinished(quest.getName(), quest.isFinished())))
            {
                mTracked.erase(id);
                continue;
            }
            // Only a quest that has just appeared can start being tracked. When a game starts or loads, the journal's
            // quests aren't new.
            if (!appeared || !mJournalSeen)
                continue;
            QuestTracking::NewQuest newQuest;
            newQuest.mNote = QuestLog::isNote(id, quest.getName());
            for (const auto& [otherId, other] : journal->getQuests())
            {
                if (otherId == id || !mInJournal.contains(otherId) || quest.getName().empty()
                    || other.getName() != quest.getName())
                    continue;
                const bool wasTracked = trackedBefore.contains(otherId) || mTracked.contains(otherId);
                newQuest.mContinuesQuest |= !finished.isFinished(other.getName(), other.isFinished()) || wasTracked;
                newQuest.mQuestTracked |= wasTracked;
            }
            if (QuestTracking::tracksNewQuest(newQuest, autoTrack))
                mTracked.insert(id);
        }
        if (mJournalSeen)
            return anyMoved;
        // A loaded game's tracked quests come from the save. A save from before the game kept them tracks the quest
        // with the newest entry instead. The journal shows the quests that share its name as one, such as the steps
        // of a main quest's chapter, so those are tracked too.
        mJournalSeen = true;
        if (!autoTrack || mTrackedRestored)
            return anyMoved;
        const auto& entries = journal->getEntries();
        for (auto it = entries.rbegin(); it != entries.rend(); ++it)
        {
            const auto quest = journal->getQuests().find(it->mTopic);
            if (quest == journal->getQuests().end()
                || finished.isFinished(quest->second.getName(), quest->second.isFinished())
                || QuestLog::isNote(quest->first, quest->second.getName()))
                continue;
            for (const auto& [id, other] : journal->getQuests())
                if (QuestTracking::isTrackable(
                        other.begin() != other.end(), finished.isFinished(other.getName(), other.isFinished()))
                    && other.getName() == quest->second.getName())
                    mTracked.insert(id);
            break;
        }
        return anyMoved;
    }

    std::vector<MWWorld::Ptr> QuestMarkers::findPlaced(const ESM::RefId& id) const
    {
        std::vector<MWWorld::Ptr> found;
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
        const int count = store.getRefCount(id);
        if (count == 0 || count > sMaxPlacements)
            return found;
        MWWorld::WorldModel& worldModel = *MWBase::Environment::get().getWorldModel();
        if (count == 1)
        {
            // Looking in the cell the content files place the object in is quick, and finds it unless something
            // moved it. Looking it up by ID searches every cell the game has loaded, one after another, which is
            // slow once the player has been to many places.
            MWWorld::Ptr ptr = worldModel.getCell(store.getRefCells(id).front()->mId).getPtr(id);
            if (!ptr.isEmpty())
            {
                found.push_back(ptr);
                return found;
            }
            // A single object can have moved, such as a person a script sent elsewhere, and the world model finds it.
            ptr = worldModel.getPtrByRefId(id);
            if (!ptr.isEmpty())
                found.push_back(ptr);
            return found;
        }
        for (const ESM::Cell* cell : store.getRefCells(id))
        {
            worldModel.getCell(cell->mId).forEach([&](const MWWorld::Ptr& ptr) {
                if (ptr.getCellRef().getRefId() == id)
                    found.push_back(ptr);
                return true;
            });
        }
        return found;
    }

    std::vector<MWWorld::Ptr> QuestMarkers::nearestMember(const QuestTargets::Objective& objective) const
    {
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
        const std::string cellPrefix = objective.mCell.empty() ? std::string() : objective.mCell.getRefIdString();
        ESM::RefId best;
        std::size_t bestDoors = std::numeric_limits<std::size_t>::max();
        for (const ESM::RefId& member : mIndex->membersOf(objective.mFaction, objective.mRank))
        {
            if (store.getRefCount(member) != 1)
                continue;
            const ESM::Cell* cell = store.getRefCells(member).front();
            // A line can be limited to the cells whose names start with some text, such as "Mournhold".
            if (!cellPrefix.empty() && !Misc::StringUtils::ciStartsWith(cell->mName, cellPrefix))
                continue;
            const auto& route = routes().find(mLastPlayerCell, cell->mId);
            if (route && route->size() < bestDoors)
            {
                best = member;
                bestDoors = route->size();
            }
        }
        if (best.empty())
            return {};
        return findPlaced(best);
    }

    std::optional<QuestMarkers::Target> QuestMarkers::placeOfCell(
        const ESM::RefId& cellId, QuestTargets::Task task) const
    {
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
        const std::string name = cellId.getRefIdString();
        if (const ESM::Cell* cell = store.get<ESM::Cell>().search(name); cell != nullptr && !cell->isExterior())
        {
            // The place is where the player comes in, not where a door from one of its own rooms comes out.
            if (const MWWorld::DoorLink* door = routes().findInto(mLastPlayerCell, cell->mId))
                return Target{ task, ESM::RefId(), cell->mName, door->mDestPos, cell->mId };
            return std::nullopt;
        }
        // An exterior place, such as "Gnaar Mok", is the middle of its first cell, at the player's height.
        const MWWorld::Store<ESM::Cell>& cells = store.get<ESM::Cell>();
        for (auto it = cells.extBegin(); it != cells.extEnd(); ++it)
        {
            if (!Misc::StringUtils::ciEqual(it->mName, name))
                continue;
            const osg::Vec2f centre = ESM::indexToPosition(
                ESM::ExteriorCellLocation(it->getGridX(), it->getGridY(), ESM::Cell::sDefaultWorldspaceId), true);
            const float height
                = MWBase::Environment::get().getWorld()->getPlayerPtr().getRefData().getPosition().asVec3().z();
            return Target{ task, ESM::RefId(), it->mName, osg::Vec3f(centre.x(), centre.y(), height), it->mId };
        }
        return std::nullopt;
    }

    bool QuestMarkers::addObjectiveTargets(
        const QuestTargets::Way& way, const QuestTargets::Objective& objective, std::vector<Target>& targets)
    {
        using QuestTargets::Task;
        const MWWorld::Ptr player = MWBase::Environment::get().getWorld()->getPlayerPtr();
        if (objective.mTask == Task::Fetch && !objective.mObject.empty()
            && player.getClass().getContainerStore(player).count(objective.mObject) >= objective.mCount)
            return false;
        const auto add = [&](const MWWorld::Ptr& ptr, Task task, std::string name) {
            if (!isPresent(ptr) || (isDead(ptr) && !QuestTargets::marksTheDead(way, task)) || ptr.getCell() == nullptr)
                return false;
            targets.push_back(Target{ task, ptr.getCellRef().getRefId(), std::move(name),
                ptr.getRefData().getPosition().asVec3(), ptr.getCell()->getCell()->getId() });
            return true;
        };

        bool added = false;
        if (!objective.mObject.empty())
        {
            for (const MWWorld::Ptr& ptr : findPlaced(objective.mObject))
                added |= add(ptr, objective.mTask, std::string(ptr.getClass().getName(ptr)));
            // An item that isn't lying anywhere can be on someone, or in a container.
            if (!added && objective.mTask == Task::Fetch)
            {
                const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
                if (store.find(objective.mObject) == 0)
                    return false;
                const MWWorld::ManualRef item(store, objective.mObject);
                const std::string itemName(item.getPtr().getClass().getName(item.getPtr()));
                // A holder can be a corpse, such as the one that carries a pipe someone wants back.
                for (const ESM::RefId& holder : mIndex->holdersOf(objective.mObject))
                    for (const MWWorld::Ptr& ptr : findPlaced(holder))
                    {
                        if (!ptr.getRefData().isEnabled() || ptr.getCell() == nullptr
                            || ptr.getClass().getContainerStore(ptr).count(objective.mObject) <= 0)
                            continue;
                        targets.push_back(Target{ Task::Fetch, objective.mObject, itemName,
                            ptr.getRefData().getPosition().asVec3(), ptr.getCell()->getCell()->getId() });
                        added = true;
                    }
            }
        }
        else if (!objective.mFaction.empty())
        {
            for (const MWWorld::Ptr& ptr : nearestMember(objective))
                added |= add(ptr, objective.mTask, std::string(ptr.getClass().getName(ptr)));
        }
        else if (!objective.mCell.empty())
        {
            if (const std::optional<Target> place = placeOfCell(objective.mCell, objective.mTask))
            {
                targets.push_back(*place);
                added = true;
            }
        }
        return added;
    }

    bool QuestMarkers::isOutOfReach(const QuestTargets::Way& way)
    {
        const MWWorld::Ptr player = MWBase::Environment::get().getWorld()->getPlayerPtr();
        std::vector<Target> found;
        for (const QuestTargets::Objective& objective : way.mObjectives)
        {
            if (objective.mObject.empty())
                continue;
            // Someone to talk to who is dead, or gone, such as a person a script disabled.
            if (objective.mTask == QuestTargets::Task::Talk)
            {
                const std::vector<MWWorld::Ptr> placed = findPlaced(objective.mObject);
                if (!placed.empty() && std::none_of(placed.begin(), placed.end(), isAlive))
                    return true;
                continue;
            }
            if (objective.mTask != QuestTargets::Task::Fetch)
                continue;
            if (player.getClass().getContainerStore(player).count(objective.mObject) >= objective.mCount)
                continue;
            if (!addObjectiveTargets(way, objective, found))
                return true;
        }
        return false;
    }

    QuestCorrections::Progress QuestMarkers::questProgress()
    {
        MWBase::Journal* journal = MWBase::Environment::get().getJournal();
        QuestCorrections::Progress progress;
        progress.mStage = [journal](const ESM::RefId& quest) { return journal->getJournalIndex(quest); };
        progress.mFinished = [journal](const ESM::RefId& quest) {
            const auto it = journal->getQuests().find(quest);
            return it != journal->getQuests().end() && it->second.isFinished();
        };
        progress.mDead = [](const ESM::RefId& id) {
            return MWBase::Environment::get().getMechanicsManager()->countDeaths(id) > 0;
        };
        progress.mGlobal = [](std::string_view name) {
            MWBase::World* world = MWBase::Environment::get().getWorld();
            const std::string variable(name);
            return world->getGlobalVariableType(variable) == ' ' ? 0.f : world->getGlobalFloat(variable);
        };
        progress.mCarried = [](const ESM::RefId& id) {
            const MWWorld::Ptr player = MWBase::Environment::get().getWorld()->getPlayerPtr();
            return player.getClass().getContainerStore(player).count(id);
        };
        return progress;
    }

    void QuestMarkers::addTargets(const ESM::RefId& quest, int stage, std::vector<Target>& targets)
    {
        using QuestTargets::Task;
        MWBase::World* world = MWBase::Environment::get().getWorld();
        MWBase::Journal* journal = MWBase::Environment::get().getJournal();
        QuestTargets::Rule rule = QuestTargets::Rule::Lowest;
        if (Settings::gui().mQuestMarkerRule == 1)
            rule = QuestTargets::Rule::All;
        else if (Settings::gui().mQuestMarkerRule == 2)
            rule = QuestTargets::Rule::LowestAndHighest;
        // A way whose line needs a global variable, another quest's stage, the speaker's local variable or gold that
        // doesn't hold yet isn't one yet, such as a branch for when the player killed someone. So is a line for
        // players of a faction rank the player doesn't have, such as a councilor's line for the house's own members.
        // The rule leaves those out, so the next way along takes their place.
        std::vector<QuestTargets::Way> ways = mIndex->waysForward(quest, stage);
        const MWWorld::Ptr player = world->getPlayerPtr();
        const std::map<ESM::RefId, int>& ranks = player.getClass().getNpcStats(player).getFactionRanks();
        for (QuestTargets::Way& way : ways)
            way.mWaiting = !QuestTargets::playerRankAllows(way, ranks)
                || !std::all_of(way.mChecks.begin(), way.mChecks.end(), [&](const auto& condition) {
                       if (condition.mFunction == ESM::DialogueCondition::Function_Global)
                       {
                           if (world->getGlobalVariableType(condition.mVariable) == ' ')
                               return true;
                           return QuestTargets::compare(condition, world->getGlobalFloat(condition.mVariable));
                       }
                       if (condition.mFunction == ESM::DialogueCondition::Function_Item)
                           return QuestTargets::compare(condition,
                               static_cast<float>(player.getClass().getContainerStore(player).count(
                                   ESM::RefId::stringRefId(condition.mVariable))));
                       if (condition.mFunction == ESM::DialogueCondition::Function_Local)
                       {
                           const std::vector<MWWorld::Ptr> speaker
                               = way.mSpeaker.empty() ? std::vector<MWWorld::Ptr>() : findPlaced(way.mSpeaker);
                           if (speaker.empty())
                               return true;
                           const ESM::RefId script = speaker.front().getClass().getScript(speaker.front());
                           MWScript::Locals& locals = speaker.front().getRefData().getLocals();
                           if (script.empty() || !locals.hasVar(script, condition.mVariable))
                               return true;
                           return QuestTargets::compare(condition, locals.getFloatVar(script, condition.mVariable));
                       }
                       return QuestTargets::compare(condition,
                           static_cast<float>(journal->getJournalIndex(ESM::RefId::stringRefId(condition.mVariable))));
                   });
        for (QuestTargets::Way& way : ways)
            way.mOutOfReach = isOutOfReach(way);
        const QuestCorrections::Entry* entry = mCorrections.find(quest, stage);
        std::vector<QuestTargets::Way> chosen = QuestCorrections::chooseWays(std::move(ways), entry, rule);
        if (entry != nullptr)
        {
            const QuestCorrections::Progress progress = questProgress();
            std::vector<QuestTargets::Way> extra = QuestCorrections::targetWays(*entry, &progress);
            chosen.insert(chosen.end(), std::make_move_iterator(extra.begin()), std::make_move_iterator(extra.end()));
        }
        for (const QuestTargets::Way& way : chosen)
        {
            // Kills, fetches and visits come first. The talk they lead to is marked once they're done.
            const std::size_t first = targets.size();
            bool before = false;
            for (const QuestTargets::Objective& objective : way.mObjectives)
            {
                if (objective.mTask == Task::Talk && before)
                    continue;
                if (addObjectiveTargets(way, objective, targets) && objective.mTask != Task::Talk)
                    before = true;
            }
            for (std::size_t i = first; i < targets.size(); ++i)
                targets[i].mOptional = way.mOptional;
        }
    }

    const MWWorld::DoorRoutes& QuestMarkers::routes() const
    {
        if (!mRoutes)
            mRoutes.emplace(MWBase::Environment::get().getESMStore()->getTeleportDoors());
        return *mRoutes;
    }

    void QuestMarkers::buildIndex()
    {
        if (mIndex)
            return;
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
        const auto start = std::chrono::steady_clock::now();
        mIndex = QuestTargets::Index::build(store);
        mCorrections
            = QuestCorrections::load(*MWBase::Environment::get().getResourceSystem()->getVFS(), store, *mIndex);
        Log(Debug::Info) << "Worked out the quests' ways forward in "
                         << std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count()
                         << " ms";
    }

    std::optional<osg::Vec3f> QuestMarkers::placeOutdoors(const ESM::RefId& cell, const osg::Vec3f& pos) const
    {
        if (MWWorld::routePlace(cell) == MWWorld::routePlace(sOutdoors))
            return pos;
        const auto door = mFirstDoors.find(MWWorld::routePlace(cell));
        if (door == mFirstDoors.end())
            return std::nullopt;
        return door->second->mPos;
    }

    QuestMarkers::GiverCheck QuestMarkers::wouldStart(const MWDialogue::Filter& filter,
        std::optional<const ESM::DialInfo*>& greeting, const QuestStarts::Start& start) const
    {
        const MWWorld::Store<ESM::Dialogue>& dialogues = MWBase::Environment::get().getESMStore()->get<ESM::Dialogue>();
        const MWBase::DialogueManager& dialogueManager = *MWBase::Environment::get().getDialogueManager();
        const auto greet = [&]() {
            if (!greeting)
            {
                greeting = nullptr;
                for (const ESM::Dialogue* dialogue : mGreetings)
                    if (const ESM::DialInfo* line = filter.searchIgnoringDisposition(*dialogue))
                    {
                        greeting = line;
                        break;
                    }
            }
            return *greeting;
        };
        const auto oneOf = [](const ESM::DialInfo* line, const std::vector<ESM::RefId>& lines) {
            return line != nullptr && std::find(lines.begin(), lines.end(), line->mId) != lines.end();
        };
        if (start.mGreeting)
            return oneOf(greet(), start.mLines) ? GiverCheck::Marked : GiverCheck::NotSaid;
        const ESM::Dialogue* topic = dialogues.search(start.mDialogue);
        if (topic == nullptr || !oneOf(filter.searchIgnoringDisposition(*topic), start.mLines))
            return GiverCheck::NotSaid;
        if (dialogueManager.isTopicKnown(start.mDialogue))
            return GiverCheck::Marked;
        // A topic the player doesn't know yet counts when the person brings it up: their greeting names it, or their
        // answer to a topic the player knows does.
        for (const QuestStarts::Mention& mention : mStarts->mentionsOf(topic->mStringId))
        {
            if (mention.mGreeting)
            {
                if (greet() != nullptr && greet()->mId == mention.mLine)
                    return GiverCheck::Marked;
                continue;
            }
            if (!dialogueManager.isTopicKnown(mention.mDialogue))
                continue;
            const ESM::Dialogue* other = dialogues.search(mention.mDialogue);
            if (other == nullptr)
                continue;
            const ESM::DialInfo* line = filter.searchIgnoringDisposition(*other);
            if (line != nullptr && line->mId == mention.mLine)
                return GiverCheck::Marked;
        }
        return GiverCheck::TopicUnknown;
    }

    std::vector<QuestMarkers::GiverReport> QuestMarkers::reportGivers()
    {
        std::vector<GiverReport> report;
        findGivers(&report);
        return report;
    }

    void QuestMarkers::prepareStarts()
    {
        if (mStarts)
            return;
        buildIndex();
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
        const auto begin = std::chrono::steady_clock::now();
        mStarts = QuestStarts::Index::build(store);
        for (const ESM::Dialogue& dialogue : store.get<ESM::Dialogue>())
            if (dialogue.mType == ESM::Dialogue::Greeting)
                mGreetings.push_back(&dialogue);
        mFirstDoors = MWWorld::firstDoorsFromOutdoors(store.getTeleportDoors());
        // The people who say the lines, each once, with where the content places them. Someone placed more than once
        // isn't one person to mark.
        std::unordered_map<ESM::RefId, std::size_t> known;
        for (const QuestStarts::Start& start : mStarts->starts())
        {
            const std::vector<ESM::RefId> people = start.mSpeaker.empty()
                ? mIndex->membersOf(start.mFaction, start.mRank)
                : std::vector<ESM::RefId>{ start.mSpeaker };
            for (const ESM::RefId& person : people)
            {
                const auto [it, added] = known.emplace(person, mCandidates.size());
                if (added)
                {
                    if (store.getRefCount(person) != 1)
                    {
                        it->second = std::numeric_limits<std::size_t>::max();
                        continue;
                    }
                    const ESM::Cell* cell = store.getRefCells(person).front();
                    Candidate candidate{ person, cell->mId, std::nullopt, cell->isExterior(), {} };
                    if (cell->isExterior())
                    {
                        const osg::Vec2f centre
                            = ESM::indexToPosition(ESM::ExteriorCellLocation(cell->getGridX(), cell->getGridY(),
                                                       ESM::Cell::sDefaultWorldspaceId),
                                true);
                        candidate.mOutdoors = osg::Vec3f(centre.x(), centre.y(), 0.f);
                    }
                    else
                        candidate.mOutdoors = placeOutdoors(cell->mId, osg::Vec3f());
                    mCandidates.push_back(std::move(candidate));
                }
                if (it->second != std::numeric_limits<std::size_t>::max())
                    mCandidates[it->second].mStarts.push_back(&start);
            }
        }
        Log(Debug::Info) << "Found " << mStarts->starts().size()
                         << " lines that start quests or join factions, said by " << mCandidates.size()
                         << " people, in "
                         << std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - begin).count()
                         << " ms";
    }

    MWWorld::Ptr QuestMarkers::findPerson(MWWorld::WorldModel& worldModel, const Candidate& candidate) const
    {
        MWWorld::CellStore& cell = worldModel.getCell(candidate.mCell);
        MWWorld::Ptr found;
        if (cell.getState() != MWWorld::CellStore::State_Loaded)
            found = cell.getPtr(candidate.mPerson);
        else
        {
            // Only the cell's people and creatures are looked through, which is much quicker than everything in it.
            const auto look = [&](const MWWorld::Ptr& ptr) {
                if (ptr.getCellRef().getRefId() != candidate.mPerson)
                    return true;
                found = ptr;
                return false;
            };
            cell.forEachType<ESM::NPC>(look);
            if (found.isEmpty())
                cell.forEachType<ESM::Creature>(look);
        }
        if (!found.isEmpty())
            return found;
        // Someone a script moved elsewhere.
        const std::vector<MWWorld::Ptr> placed = findPlaced(candidate.mPerson);
        return placed.empty() ? MWWorld::Ptr() : placed.front();
    }

    std::optional<QuestMarkers::QuestGiver> QuestMarkers::findQuestGiver(const std::set<ESM::RefId>& quests)
    {
        prepareStarts();
        MWWorld::WorldModel& worldModel = *MWBase::Environment::get().getWorldModel();
        const MWBase::Journal& journal = *MWBase::Environment::get().getJournal();
        const auto wanted = [&](const QuestStarts::Start& start) {
            return !start.mQuest.empty() && quests.contains(start.mQuest) && journal.getJournalIndex(start.mQuest) <= 0;
        };
        // The nearest of them outdoors, measured across the ground between the places they are in outdoors: the
        // places themselves, or the doors outside. Someone with no way outdoors, such as in Mournhold, comes last.
        const MWWorld::Ptr player = MWBase::Environment::get().getWorld()->getPlayerPtr();
        const std::optional<osg::Vec3f> playerOutdoors = player.getCell() == nullptr
            ? std::nullopt
            : placeOutdoors(player.getCell()->getCell()->getId(), player.getRefData().getPosition().asVec3());
        const auto distance = [&](const MWWorld::Ptr& ptr) {
            const std::optional<osg::Vec3f> outdoors
                = placeOutdoors(ptr.getCell()->getCell()->getId(), ptr.getRefData().getPosition().asVec3());
            if (!playerOutdoors || !outdoors)
                return std::numeric_limits<float>::max();
            return osg::Vec2f(outdoors->x() - playerOutdoors->x(), outdoors->y() - playerOutdoors->y()).length();
        };
        std::optional<QuestGiver> nearest;
        float nearestDistance = std::numeric_limits<float>::max();
        for (const Candidate& candidate : mCandidates)
        {
            if (std::none_of(candidate.mStarts.begin(), candidate.mStarts.end(),
                    [&](const QuestStarts::Start* start) { return wanted(*start); }))
                continue;
            const MWWorld::Ptr ptr = findPerson(worldModel, candidate);
            if (ptr.isEmpty() || !isAlive(ptr) || ptr.getCell() == nullptr)
                continue;
            const float away = distance(ptr);
            if (nearest.has_value() && away >= nearestDistance)
                continue;
            const MWDialogue::Filter filter(ptr, -1, ptr.getClass().getCreatureStats(ptr).hasTalkedToPlayer());
            std::optional<const ESM::DialInfo*> greeting;
            for (const QuestStarts::Start* start : candidate.mStarts)
                if (wanted(*start) && wouldStart(filter, greeting, *start) == GiverCheck::Marked)
                {
                    nearest = QuestGiver{ start->mQuest, ptr };
                    nearestDistance = away;
                    break;
                }
        }
        return nearest;
    }

    void QuestMarkers::findGivers(std::vector<GiverReport>* report)
    {
        mGivers.clear();
        if (!Settings::gui().mNewQuestMarkers && report == nullptr)
            return;
        prepareStarts();
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
        MWWorld::WorldModel& worldModel = *MWBase::Environment::get().getWorldModel();
        const MWWorld::Ptr player = MWBase::Environment::get().getWorld()->getPlayerPtr();
        const std::optional<osg::Vec3f> playerOutdoors
            = placeOutdoors(mLastPlayerCell, player.getRefData().getPosition().asVec3());
        const std::map<ESM::RefId, int>& ranks = player.getClass().getNpcStats(player).getFactionRanks();
        MWBase::Journal* journal = MWBase::Environment::get().getJournal();
        // Half the width of a cell across its corners: someone in an exterior cell can be this far from its middle.
        constexpr float halfDiagonal = ESM::Land::REAL_SIZE * 0.7072f;
        // Where the player has no way outdoors, such as in Mournhold, the places near enough are those within two
        // doors.
        std::unordered_map<ESM::RefId, std::size_t> doorsAway;
        if (!playerOutdoors)
            doorsAway = MWWorld::placesWithinDoors(store.getTeleportDoors(), mLastPlayerCell, 2);
        const auto done = [&](const QuestStarts::Start& start) {
            return !start.mQuest.empty() ? journal->getJournalIndex(start.mQuest) > 0 : ranks.contains(start.mJoins);
        };
        for (const Candidate& candidate : mCandidates)
        {
            if (report == nullptr
                && std::all_of(candidate.mStarts.begin(), candidate.mStarts.end(),
                    [&](const QuestStarts::Start* start) { return done(*start); }))
                continue;
            // Most people are ruled out by where the content places them, before finding them in the world.
            if (playerOutdoors)
            {
                if (!candidate.mOutdoors)
                    continue;
                const osg::Vec2f across(
                    candidate.mOutdoors->x() - playerOutdoors->x(), candidate.mOutdoors->y() - playerOutdoors->y());
                const float slack = candidate.mExterior ? halfDiagonal : 0.f;
                if (across.length() > QuestStarts::sNearby + slack)
                    continue;
            }
            else if (!doorsAway.contains(MWWorld::routePlace(candidate.mCell)))
                continue;
            const MWWorld::Ptr ptr = findPerson(worldModel, candidate);
            const auto check = [&](const QuestStarts::Start& start, GiverCheck result) {
                if (report != nullptr)
                    report->push_back(GiverReport{ candidate.mPerson, start, result });
            };
            const auto checkAll = [&](GiverCheck result) {
                for (const QuestStarts::Start* start : candidate.mStarts)
                    check(*start, result);
            };
            if (ptr.isEmpty() || !isAlive(ptr) || ptr.getCell() == nullptr)
            {
                checkAll(GiverCheck::Gone);
                continue;
            }
            const ESM::RefId personCell = ptr.getCell()->getCell()->getId();
            const osg::Vec3f pos = ptr.getRefData().getPosition().asVec3();
            const std::optional<osg::Vec3f> personOutdoors = placeOutdoors(personCell, pos);
            std::optional<std::size_t> doorsBetween;
            if (const auto it = doorsAway.find(MWWorld::routePlace(personCell)); it != doorsAway.end())
                doorsBetween = it->second;
            if (!QuestStarts::isNearby(playerOutdoors, personOutdoors, doorsBetween))
                continue;
            if (ptr.getClass().getCreatureStats(ptr).getAiSequence().isInCombat())
            {
                checkAll(GiverCheck::InCombat);
                continue;
            }
            const MWDialogue::Filter filter(ptr, -1, ptr.getClass().getCreatureStats(ptr).hasTalkedToPlayer());
            std::optional<const ESM::DialInfo*> greeting;
            bool marked = false;
            for (const QuestStarts::Start* start : candidate.mStarts)
            {
                if (done(*start))
                {
                    check(*start, start->mQuest.empty() ? GiverCheck::Member : GiverCheck::Started);
                    continue;
                }
                if (marked && report == nullptr)
                    break;
                const GiverCheck result = wouldStart(filter, greeting, *start);
                check(*start, result);
                marked |= result == GiverCheck::Marked;
            }
            if (marked)
                mGivers.push_back(Target{ QuestTargets::Task::Talk, candidate.mPerson,
                    std::string(ptr.getClass().getName(ptr)), pos, personCell });
        }
    }

    void QuestMarkers::computeMarkers()
    {
        const auto place = [&](const Marker& marker, std::vector<Marker>& local, std::vector<Marker>& outdoors) {
            // In the player's place, the marker goes on the target, or on the first door on the way to it.
            if (const auto& route = routes().find(mLastPlayerCell, marker.mTargetCell))
            {
                Marker here = marker;
                if (!route->empty())
                {
                    here.mPos = route->front()->mPos;
                    here.mCell = route->front()->mCell;
                    here.mDoor = true;
                }
                local.push_back(here);
            }
            // Outdoors, the marker goes on the target, or on the door into the place it is in.
            if (const auto& route = routes().find(sOutdoors, marker.mTargetCell))
            {
                Marker outside = marker;
                if (!route->empty())
                {
                    outside.mPos = route->front()->mPos;
                    outside.mCell = route->front()->mCell;
                    outside.mDoor = true;
                }
                outdoors.push_back(outside);
            }
        };
        // Several targets behind one door share its marker, which is optional only if they all are. An optional marker
        // in the same place as another marker of the same quest isn't needed, and neither is a new quest's marker in
        // the same place as a tracked quest's.
        const auto dedupe = [](std::vector<Marker>& markers) {
            const auto samePlace = [](const Marker& l, const Marker& r) {
                return l.mQuestId == r.mQuestId && (l.mPos - r.mPos).length2() < 1.f;
            };
            std::vector<Marker> unique;
            for (Marker& marker : markers)
            {
                const auto known = std::find_if(unique.begin(), unique.end(),
                    [&](const Marker& other) { return samePlace(other, marker) && other.mDoor && marker.mDoor; });
                if (known == unique.end())
                    unique.push_back(std::move(marker));
                else if (!marker.mOptional)
                    known->mOptional = false;
            }
            std::erase_if(unique, [&](const Marker& marker) {
                return marker.mOptional && std::any_of(unique.begin(), unique.end(), [&](const Marker& other) {
                    return !other.mOptional && samePlace(other, marker);
                });
            });
            std::erase_if(unique, [&](const Marker& marker) {
                return marker.mNewQuest && std::any_of(unique.begin(), unique.end(), [&](const Marker& other) {
                    return !other.mNewQuest && (other.mPos - marker.mPos).length2() < 1.f;
                });
            });
            markers = std::move(unique);
        };
        const auto label = [](std::vector<Marker>& markers) {
            std::vector<QuestMarkerLabels::Named> named;
            named.reserve(markers.size());
            // The objective is a caption with a tag for its verb, such as "#{Interface:QuestTalk} Fargoth", and the
            // label is plain text, so the tag is replaced with its words.
            for (const Marker& marker : markers)
                named.push_back({ marker.mPos, marker.mQuest,
                    MyGUI::LanguageManager::getInstance().replaceTags(MyGUI::UString(marker.mObjective)).asUTF8() });
            std::vector<std::string> labels = QuestMarkerLabels::labels(named);
            for (std::size_t i = 0; i < markers.size(); ++i)
                markers[i].mLabel = std::move(labels[i]);
        };
        MWBase::Journal* journal = MWBase::Environment::get().getJournal();
        // The markers of some quests, and of the people nearby who would start one.
        const auto build = [&](const std::set<ESM::RefId>& marked, std::vector<Marker>& local,
                               std::vector<Marker>& outdoors) {
            std::set<ESM::RefId> targets;
            if (Settings::gui().mQuestMarkers && !marked.empty())
            {
                buildIndex();
                // A quest's correction can follow quests that help with it, which are marked as if tracked.
                std::vector<ESM::RefId> quests(marked.begin(), marked.end());
                const QuestCorrections::Progress progress = questProgress();
                for (const ESM::RefId& id : marked)
                    if (const QuestCorrections::Entry* entry = mCorrections.find(id, journal->getJournalIndex(id)))
                        for (const ESM::RefId& followed : QuestCorrections::followedQuests(*entry, progress))
                            if (std::find(quests.begin(), quests.end(), followed) == quests.end())
                                quests.push_back(followed);
                for (const ESM::RefId& id : quests)
                {
                    const auto quest = journal->getQuests().find(id);
                    if (quest == journal->getQuests().end())
                        continue;
                    std::vector<Target> found;
                    addTargets(id, quest->second.getIndex(), found);
                    const std::string questName(quest->second.getName());
                    for (const Target& target : found)
                    {
                        targets.insert(target.mId);
                        place(Marker{ id, questName, objectiveText(target.mTask, target.mName), target.mTask,
                                  target.mId, target.mCell, target.mPos, target.mCell, false, target.mOptional },
                            local, outdoors);
                    }
                }
            }
            // Someone who is also a marked quest's target shows that quest's marker only.
            if (Settings::gui().mNewQuestMarkers)
                for (const Target& giver : mGivers)
                    if (!targets.contains(giver.mId))
                        place(Marker{ ESM::RefId(), std::string(), objectiveText(giver.mTask, giver.mName), giver.mTask,
                                  giver.mId, giver.mCell, giver.mPos, giver.mCell, false, false, true },
                            local, outdoors);
            dedupe(local);
            dedupe(outdoors);
            label(local);
            label(outdoors);
        };

        std::vector<Marker> local;
        std::vector<Marker> outdoors;
        build(mTracked, local, outdoors);
        // Every quest's markers keep what they were worked out as, unless something they depend on has changed.
        std::vector<Marker> allLocal = mAllLocalMarkers;
        std::vector<Marker> allOutdoors = mAllWorldMarkers;
        if (mShowAll && mAllStale)
        {
            // The tracked quests show too, even ones the player archived.
            std::set<ESM::RefId> all = mTracked;
            const QuestTracking::FinishedNames finished = finishedNames(*journal);
            for (const auto& [id, quest] : journal->getQuests())
                if (QuestTracking::showsWithAllQuests(quest.begin() != quest.end(),
                        finished.isFinished(quest.getName(), quest.isFinished()), QuestLog::isNote(id, quest.getName()),
                        quest.isArchived()))
                    all.insert(id);
            allLocal.clear();
            allOutdoors.clear();
            build(all, allLocal, allOutdoors);
            mAllStale = false;
        }
        const auto same = [](const std::vector<Marker>& l, const std::vector<Marker>& r) {
            return std::equal(l.begin(), l.end(), r.begin(), r.end(), [](const Marker& a, const Marker& b) {
                return a.mQuest == b.mQuest && a.mObjective == b.mObjective && a.mOptional == b.mOptional
                    && a.mNewQuest == b.mNewQuest && a.mLabel == b.mLabel && (a.mPos - b.mPos).length2() < 1.f;
            });
        };
        if (same(local, mLocalMarkers) && same(outdoors, mWorldMarkers) && same(allLocal, mAllLocalMarkers)
            && same(allOutdoors, mAllWorldMarkers))
            return;
        mLocalMarkers = std::move(local);
        mWorldMarkers = std::move(outdoors);
        mAllLocalMarkers = std::move(allLocal);
        mAllWorldMarkers = std::move(allOutdoors);
        ++mGeneration;
    }

    void QuestMarkers::setShowAll(bool showAll)
    {
        if (showAll == mShowAll)
            return;
        mShowAll = showAll;
        mAllStale = true;
        if (!showAll)
        {
            mAllLocalMarkers.clear();
            mAllWorldMarkers.clear();
        }
        // The map draws its markers again when the generation changes, and the next update works them out.
        ++mGeneration;
        mTimer = sUpdateInterval;
    }
}
