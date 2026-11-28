#ifndef OPENMW_MWWORLD_DOORROUTE_H
#define OPENMW_MWWORLD_DOORROUTE_H

#include <map>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include <osg/Vec3f>

#include <components/esm/refid.hpp>

namespace MWWorld
{
    /// A door placed in the content that takes the player to another place.
    struct DoorLink
    {
        ESM::RefId mCell;
        osg::Vec3f mPos;
        ESM::RefId mDestCell;
        osg::Vec3f mDestPos;
    };

    /// The place a cell belongs to for routes. Every exterior cell of Morrowind's exterior is one place, since the
    /// player can walk between them. An interior is a place of its own.
    ESM::RefId routePlace(const ESM::RefId& cell);

    /// The doors the player goes through from one cell to another, fewest first. Empty when both cells are in the
    /// same place, and nothing when no doors lead there, such as to Mournhold, which the player is teleported to.
    std::optional<std::vector<const DoorLink*>> findDoorRoute(
        std::span<const DoorLink> doors, const ESM::RefId& from, const ESM::RefId& to);

    /// For every place the player can reach from outdoors, the first door of the route there through the fewest doors:
    /// the door outside that leads towards it. Found in one search, which is much quicker than a route to each place.
    std::unordered_map<ESM::RefId, const DoorLink*> firstDoorsFromOutdoors(std::span<const DoorLink> doors);

    /// The places within a number of doors of a cell, each with the fewest doors on the way there. The cell's own
    /// place is there with none.
    std::unordered_map<ESM::RefId, std::size_t> placesWithinDoors(
        std::span<const DoorLink> doors, const ESM::RefId& from, std::size_t most);

    /// The door the player comes into a cell through from another cell: the last door of the route there, or else a
    /// door from outdoors, or else any door into it. A cell has doors from its own rooms too, such as an inn's
    /// bedrooms, and coming out of one of those isn't arriving. Nothing when no door leads there.
    const DoorLink* findDoorInto(std::span<const DoorLink> doors, const ESM::RefId& from, const ESM::RefId& cell);

    /// Routes between places, like findDoorRoute and findDoorInto, for code that asks for many. The doors are indexed
    /// once, and each route is worked out once and remembered, since the doors don't change during a game.
    class DoorRoutes
    {
    public:
        explicit DoorRoutes(std::span<const DoorLink> doors);

        const std::optional<std::vector<const DoorLink*>>& find(const ESM::RefId& from, const ESM::RefId& to) const;

        const DoorLink* findInto(const ESM::RefId& from, const ESM::RefId& cell) const;

    private:
        std::span<const DoorLink> mDoors;
        std::unordered_multimap<ESM::RefId, const DoorLink*> mDoorsFrom;
        mutable std::map<std::pair<ESM::RefId, ESM::RefId>, std::optional<std::vector<const DoorLink*>>> mRoutes;
    };
}

#endif
