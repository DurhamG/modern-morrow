#include "questmarkerlabels.hpp"

#include <algorithm>

namespace MWGui::QuestMarkerLabels
{
    std::vector<std::string> labels(const std::vector<Named>& markers)
    {
        // Markers closer together than this are in the same place, as the quest markers' own merging treats them.
        constexpr float samePlace = 1.f;
        std::vector<std::string> result;
        result.reserve(markers.size());
        for (const Named& marker : markers)
        {
            std::vector<std::string_view> names;
            for (const Named& other : markers)
            {
                if ((other.mPos - marker.mPos).length2() >= samePlace * samePlace)
                    continue;
                const std::string_view name = other.mQuest.empty() ? other.mObjective : other.mQuest;
                if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end())
                    names.push_back(name);
            }
            std::string label;
            for (const std::string_view name : names)
            {
                if (!label.empty())
                    label += '\n';
                label += name;
            }
            result.push_back(std::move(label));
        }
        return result;
    }
}
