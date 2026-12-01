#ifndef OPENMW_MWGUI_QUESTMARKERLABELS_H
#define OPENMW_MWGUI_QUESTMARKERLABELS_H

#include <string>
#include <vector>

#include <osg/Vec3f>

namespace MWGui::QuestMarkerLabels
{
    /// What a label needs to know about a quest marker.
    struct Named
    {
        osg::Vec3f mPos;
        /// The quest's name, or nothing for someone who would start a quest.
        std::string mQuest;
        /// What to do there, such as "Talk to Fargoth".
        std::string mObjective;
    };

    /// The text that names each marker, when the mouse is over it or a finger taps it. It lists the quests that have a
    /// marker in the same place, such as several quests whose way leads through one door, one per line, in the order
    /// of their first marker. A marker without a quest's name, such as for someone who would start a quest, is named by
    /// what to do there.
    std::vector<std::string> labels(const std::vector<Named>& markers);
}

#endif
