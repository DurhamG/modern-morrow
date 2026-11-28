#include "doorroute.hpp"

#include <deque>
#include <unordered_map>
#include <unordered_set>

#include <components/esm3/loadcell.hpp>

namespace MWWorld
{
    ESM::RefId routePlace(const ESM::RefId& cell)
    {
        if (cell.is<ESM::ESM3ExteriorCellRefId>())
            return ESM::Cell::sDefaultWorldspaceId;
        return cell;
    }

    std::optional<std::vector<const DoorLink*>> findDoorRoute(
        std::span<const DoorLink> doors, const ESM::RefId& from, const ESM::RefId& to)
    {
        const ESM::RefId start = routePlace(from);
        const ESM::RefId goal = routePlace(to);
        if (start == goal)
            return std::vector<const DoorLink*>();

        std::unordered_multimap<ESM::RefId, const DoorLink*> doorsFrom;
        for (const DoorLink& door : doors)
            doorsFrom.emplace(routePlace(door.mCell), &door);

        // A search by doors, so the first route found goes through the fewest. Each place remembers the door the
        // player came in through.
        std::unordered_map<ESM::RefId, const DoorLink*> cameThrough{ { start, nullptr } };
        std::deque<ESM::RefId> queue{ start };
        while (!queue.empty())
        {
            const ESM::RefId place = queue.front();
            queue.pop_front();
            const auto [begin, end] = doorsFrom.equal_range(place);
            for (auto it = begin; it != end; ++it)
            {
                const ESM::RefId next = routePlace(it->second->mDestCell);
                if (cameThrough.contains(next))
                    continue;
                cameThrough.emplace(next, it->second);
                if (next == goal)
                {
                    std::vector<const DoorLink*> route;
                    for (ESM::RefId at = goal; at != start;)
                    {
                        const DoorLink* door = cameThrough.at(at);
                        route.push_back(door);
                        at = routePlace(door->mCell);
                    }
                    return std::vector<const DoorLink*>(route.rbegin(), route.rend());
                }
                queue.push_back(next);
            }
        }
        return std::nullopt;
    }

    std::unordered_map<ESM::RefId, const DoorLink*> firstDoorsFromOutdoors(std::span<const DoorLink> doors)
    {
        std::unordered_multimap<ESM::RefId, const DoorLink*> doorsFrom;
        for (const DoorLink& door : doors)
            doorsFrom.emplace(routePlace(door.mCell), &door);

        // A search by doors from outdoors, so each place is first reached through the fewest doors. A place keeps the
        // first door of the route the search reached it by.
        const ESM::RefId outdoors = ESM::Cell::sDefaultWorldspaceId;
        std::unordered_map<ESM::RefId, const DoorLink*> firstDoors;
        std::deque<ESM::RefId> queue{ outdoors };
        while (!queue.empty())
        {
            const ESM::RefId place = queue.front();
            queue.pop_front();
            const auto [begin, end] = doorsFrom.equal_range(place);
            for (auto it = begin; it != end; ++it)
            {
                const ESM::RefId next = routePlace(it->second->mDestCell);
                if (next == outdoors || firstDoors.contains(next))
                    continue;
                firstDoors.emplace(next, place == outdoors ? it->second : firstDoors.at(place));
                queue.push_back(next);
            }
        }
        return firstDoors;
    }

    std::unordered_map<ESM::RefId, std::size_t> placesWithinDoors(
        std::span<const DoorLink> doors, const ESM::RefId& from, std::size_t most)
    {
        const ESM::RefId start = routePlace(from);
        std::unordered_map<ESM::RefId, std::size_t> reached{ { start, 0 } };
        std::unordered_set<ESM::RefId> frontier{ start };
        for (std::size_t count = 1; count <= most && !frontier.empty(); ++count)
        {
            std::unordered_set<ESM::RefId> next;
            for (const DoorLink& door : doors)
            {
                if (!frontier.contains(routePlace(door.mCell)))
                    continue;
                const ESM::RefId place = routePlace(door.mDestCell);
                if (reached.emplace(place, count).second)
                    next.insert(place);
            }
            frontier = std::move(next);
        }
        return reached;
    }

    const DoorLink* findDoorInto(std::span<const DoorLink> doors, const ESM::RefId& from, const ESM::RefId& cell)
    {
        if (const auto route = findDoorRoute(doors, from, cell); route && !route->empty())
            return route->back();
        const DoorLink* any = nullptr;
        for (const DoorLink& door : doors)
        {
            if (routePlace(door.mDestCell) != routePlace(cell))
                continue;
            if (routePlace(door.mCell) == ESM::Cell::sDefaultWorldspaceId)
                return &door;
            if (any == nullptr)
                any = &door;
        }
        return any;
    }
}
