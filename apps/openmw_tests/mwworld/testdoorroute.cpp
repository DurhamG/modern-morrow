#include "apps/openmw/mwworld/doorroute.hpp"

#include <components/esm3/loadcell.hpp>

#include <gtest/gtest.h>

namespace
{
    using namespace MWWorld;

    const ESM::RefId outsideA = ESM::RefId::esm3ExteriorCell(-3, -2);
    const ESM::RefId outsideB = ESM::RefId::esm3ExteriorCell(-2, -2);
    const ESM::RefId guild = ESM::RefId::stringRefId("Balmora, Guild of Fighters");
    const ESM::RefId guildUpstairs = ESM::RefId::stringRefId("Balmora, Guild of Fighters, Upstairs");
    const ESM::RefId house = ESM::RefId::stringRefId("Balmora, Caius Cosades' House");
    const ESM::RefId mournhold = ESM::RefId::stringRefId("Mournhold, Plaza Brindisi Dorom");

    DoorLink door(ESM::RefId from, ESM::RefId to, float x = 0)
    {
        return DoorLink{ from, osg::Vec3f(x, 0, 0), to, osg::Vec3f() };
    }

    const std::vector<DoorLink> doors{
        door(outsideA, guild, 1),
        door(guild, outsideA, 2),
        door(guild, guildUpstairs, 3),
        door(guildUpstairs, guild, 4),
        door(outsideB, house, 5),
        door(house, outsideB, 6),
    };

    TEST(MWWorldDoorRouteTest, everyExteriorCellIsOnePlace)
    {
        EXPECT_EQ(routePlace(outsideA), ESM::Cell::sDefaultWorldspaceId);
        EXPECT_EQ(routePlace(outsideA), routePlace(outsideB));
        EXPECT_EQ(routePlace(guild), guild);
    }

    TEST(MWWorldDoorRouteTest, noDoorsWithinOnePlace)
    {
        const auto route = findDoorRoute(doors, outsideA, outsideB);
        ASSERT_TRUE(route.has_value());
        EXPECT_TRUE(route->empty());
    }

    TEST(MWWorldDoorRouteTest, fromOutsideToAnUpperFloorGoesThroughTwoDoors)
    {
        const auto route = findDoorRoute(doors, outsideB, guildUpstairs);
        ASSERT_TRUE(route.has_value());
        ASSERT_EQ(route->size(), 2u);
        EXPECT_EQ((*route)[0]->mPos.x(), 1);
        EXPECT_EQ((*route)[1]->mPos.x(), 3);
    }

    TEST(MWWorldDoorRouteTest, fromOneInteriorToAnotherGoesOutside)
    {
        const auto route = findDoorRoute(doors, guildUpstairs, house);
        ASSERT_TRUE(route.has_value());
        ASSERT_EQ(route->size(), 3u);
        EXPECT_EQ((*route)[0]->mPos.x(), 4);
        EXPECT_EQ((*route)[1]->mPos.x(), 2);
        EXPECT_EQ((*route)[2]->mPos.x(), 5);
    }

    TEST(MWWorldDoorRouteTest, aPlaceNoDoorLeadsToHasNoRoute)
    {
        EXPECT_FALSE(findDoorRoute(doors, outsideA, mournhold).has_value());
    }

    TEST(MWWorldDoorRouteTest, theDoorIntoACellIsTheLastOfTheRoute)
    {
        const std::vector<DoorLink> inn{
            door(outsideA, guild, 1),
            door(guildUpstairs, guild, 2),
            door(guild, guildUpstairs, 3),
        };
        // From upstairs, the player comes down through the upstairs door.
        const DoorLink* fromUpstairs = findDoorInto(inn, guildUpstairs, guild);
        ASSERT_NE(fromUpstairs, nullptr);
        EXPECT_EQ(fromUpstairs->mPos.x(), 2);
        // From anywhere else, through the door from outside, not the one from upstairs.
        const DoorLink* fromOutside = findDoorInto(inn, outsideB, guild);
        ASSERT_NE(fromOutside, nullptr);
        EXPECT_EQ(fromOutside->mPos.x(), 1);
    }

    TEST(MWWorldDoorRouteTest, inTheCellAlreadyTheDoorFromOutsideWins)
    {
        const std::vector<DoorLink> inn{
            door(guildUpstairs, guild, 2),
            door(outsideA, guild, 1),
        };
        const DoorLink* door = findDoorInto(inn, guild, guild);
        ASSERT_NE(door, nullptr);
        EXPECT_EQ(door->mPos.x(), 1);
        EXPECT_EQ(findDoorInto(inn, guild, mournhold), nullptr);
    }

    TEST(MWWorldDoorRouteTest, firstDoorsFromOutdoorsShouldGiveTheDoorOutsideOfEveryPlace)
    {
        const std::unordered_map<ESM::RefId, const DoorLink*> first = firstDoorsFromOutdoors(doors);
        ASSERT_TRUE(first.contains(guild));
        EXPECT_EQ(first.at(guild)->mPos.x(), 1);
        ASSERT_TRUE(first.contains(guildUpstairs));
        EXPECT_EQ(first.at(guildUpstairs)->mPos.x(), 1);
        ASSERT_TRUE(first.contains(house));
        EXPECT_EQ(first.at(house)->mPos.x(), 5);
        EXPECT_FALSE(first.contains(mournhold));
        EXPECT_FALSE(first.contains(routePlace(outsideA)));
    }

    TEST(MWWorldDoorRouteTest, firstDoorsFromOutdoorsShouldMatchTheFewestDoorsRoute)
    {
        const std::vector<DoorLink> twoWays{
            door(outsideA, guild, 1),
            door(guild, guildUpstairs, 2),
            door(outsideB, guildUpstairs, 3),
        };
        EXPECT_EQ(firstDoorsFromOutdoors(twoWays).at(guildUpstairs)->mPos.x(), 3);
    }

    TEST(MWWorldDoorRouteTest, placesWithinDoorsShouldCountTheFewestDoors)
    {
        const std::unordered_map<ESM::RefId, std::size_t> one = placesWithinDoors(doors, guildUpstairs, 1);
        EXPECT_EQ(one.size(), 2u);
        EXPECT_EQ(one.at(guildUpstairs), 0u);
        EXPECT_EQ(one.at(guild), 1u);
        const std::unordered_map<ESM::RefId, std::size_t> three = placesWithinDoors(doors, guildUpstairs, 3);
        EXPECT_EQ(three.at(routePlace(outsideA)), 2u);
        EXPECT_EQ(three.at(house), 3u);
        EXPECT_FALSE(three.contains(mournhold));
    }

    TEST(MWWorldDoorRouteTest, doorRoutesShouldGiveTheSameRoutesAndRememberThem)
    {
        const DoorRoutes routes(doors);
        const ESM::RefId places[] = { outsideA, outsideB, guild, guildUpstairs, house, mournhold };
        for (const ESM::RefId& from : places)
            for (const ESM::RefId& to : places)
            {
                EXPECT_EQ(routes.find(from, to), findDoorRoute(doors, from, to));
                EXPECT_EQ(&routes.find(from, to), &routes.find(from, to));
                EXPECT_EQ(routes.findInto(from, to), findDoorInto(doors, from, to));
            }
    }
}
