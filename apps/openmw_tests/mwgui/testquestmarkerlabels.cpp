#include "apps/openmw/mwgui/questmarkerlabels.hpp"

#include <gtest/gtest.h>

namespace
{
    using namespace MWGui::QuestMarkerLabels;

    TEST(MWGuiQuestMarkerLabelsTest, aMarkerShouldBeNamedAfterItsQuest)
    {
        const std::vector<Named> markers{ { osg::Vec3f(0, 0, 0), "Report to Caius Cosades", "Talk to Caius Cosades" } };
        EXPECT_EQ(labels(markers), std::vector<std::string>{ "Report to Caius Cosades" });
    }

    TEST(MWGuiQuestMarkerLabelsTest, aMarkerWithoutAQuestShouldBeNamedByWhatToDo)
    {
        const std::vector<Named> markers{ { osg::Vec3f(0, 0, 0), "", "Talk to Fargoth" } };
        EXPECT_EQ(labels(markers), std::vector<std::string>{ "Talk to Fargoth" });
    }

    TEST(MWGuiQuestMarkerLabelsTest, markersInOnePlaceShouldListEveryQuestThereOnce)
    {
        const std::vector<Named> markers{
            { osg::Vec3f(100, 0, 0), "Quest A", "Talk to A" },
            { osg::Vec3f(100.5f, 0, 0), "Quest B", "Talk to B" },
            { osg::Vec3f(100, 0.5f, 0), "Quest A", "Find the ring" },
            { osg::Vec3f(500, 0, 0), "Quest C", "Talk to C" },
        };
        const std::vector<std::string> expected{ "Quest A\nQuest B", "Quest A\nQuest B", "Quest A\nQuest B",
            "Quest C" };
        EXPECT_EQ(labels(markers), expected);
    }

    TEST(MWGuiQuestMarkerLabelsTest, markersFurtherApartThanAUnitShouldBeNamedApart)
    {
        const std::vector<Named> markers{
            { osg::Vec3f(0, 0, 0), "Quest A", "" },
            { osg::Vec3f(1.5f, 0, 0), "Quest B", "" },
        };
        const std::vector<std::string> expected{ "Quest A", "Quest B" };
        EXPECT_EQ(labels(markers), expected);
    }
}
