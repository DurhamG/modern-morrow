#include "questcompletion.hpp"

#include <algorithm>
#include <map>
#include <optional>

#include <yaml-cpp/yaml.h>

#include <components/misc/strings/algorithm.hpp>
#include <components/misc/strings/lower.hpp>

namespace MWGui::QuestCompletion
{
    namespace
    {
        bool matches(const Match& match, const std::string& id)
        {
            return std::any_of(match.mIdPrefixes.begin(), match.mIdPrefixes.end(),
                [&](const std::string& prefix) { return Misc::StringUtils::ciStartsWith(id, prefix); });
        }

        // A quest as the journal shows it: the IDs that share a name.
        struct Group
        {
            std::vector<std::string> mIds;
            bool mStarted = false;
            bool mFinished = false;
        };

        bool groupMatches(const Match& match, const Group& group)
        {
            return std::any_of(
                group.mIds.begin(), group.mIds.end(), [&](const std::string& id) { return matches(match, id); });
        }

        std::optional<Match> readMatch(
            const YAML::Node& node, const char* nameField, std::vector<std::string>& problems)
        {
            if (!node.IsMap() || !node[nameField] || !node["ids"] || !node["ids"].IsSequence())
            {
                problems.push_back(std::string("an entry needs a \"") + nameField + "\" and a list of \"ids\"");
                return std::nullopt;
            }
            Match match;
            match.mName = node[nameField].as<std::string>();
            for (const YAML::Node& id : node["ids"])
                match.mIdPrefixes.push_back(id.as<std::string>());
            return match;
        }
    }

    Data parse(const std::string& text, std::vector<std::string>& problems)
    {
        Data data;
        YAML::Node root;
        try
        {
            root = YAML::Load(text);
        }
        catch (const YAML::Exception& e)
        {
            problems.push_back(std::string("can't be read: ") + e.what());
            return data;
        }
        if (const YAML::Node lines = root["lines"]; lines && lines.IsSequence())
            for (const YAML::Node& line : lines)
                if (std::optional<Match> match = readMatch(line, "key", problems))
                    data.mLines.push_back(std::move(*match));
        if (const YAML::Node choices = root["choices"]; choices && choices.IsSequence())
            for (const YAML::Node& node : choices)
            {
                if (!node.IsMap() || !node["name"] || !node["branches"] || !node["branches"].IsSequence())
                {
                    problems.push_back("a choice needs a \"name\" and a list of \"branches\"");
                    continue;
                }
                Choice choice;
                choice.mName = node["name"].as<std::string>();
                for (const YAML::Node& branch : node["branches"])
                    if (std::optional<Match> match = readMatch(branch, "name", problems))
                        choice.mBranches.push_back(std::move(*match));
                if (choice.mBranches.size() < 2)
                    problems.push_back("the choice \"" + choice.mName + "\" needs two branches or more");
                else
                    data.mChoices.push_back(std::move(choice));
            }
        return data;
    }

    Result compute(const std::vector<Quest>& quests, const Data& data)
    {
        // The quests as the journal shows them. A quest with no name is kept apart by its ID.
        std::vector<Group> groups;
        std::map<std::string, std::size_t> byName;
        for (const Quest& quest : quests)
        {
            const std::string key = quest.mName.empty() ? "#" + Misc::StringUtils::lowerCase(quest.mId)
                                                        : Misc::StringUtils::lowerCase(quest.mName);
            const auto [it, inserted] = byName.emplace(key, groups.size());
            if (inserted)
                groups.emplace_back();
            Group& group = groups[it->second];
            group.mIds.push_back(quest.mId);
            group.mStarted = group.mStarted || quest.mStarted;
            group.mFinished = group.mFinished || quest.mFinished;
        }

        // Of each choice, the quests of the branches that don't count, unless the player started them.
        std::vector<bool> counts(groups.size(), true);
        for (const Choice& choice : data.mChoices)
        {
            std::vector<int> started(choice.mBranches.size(), 0);
            std::vector<int> sizes(choice.mBranches.size(), 0);
            for (std::size_t b = 0; b < choice.mBranches.size(); ++b)
                for (const Group& group : groups)
                    if (groupMatches(choice.mBranches[b], group))
                    {
                        ++sizes[b];
                        started[b] += group.mStarted ? 1 : 0;
                    }
            const bool anyStarted = std::any_of(started.begin(), started.end(), [](int n) { return n > 0; });
            const std::vector<int>& by = anyStarted ? started : sizes;
            const std::size_t chosen = std::max_element(by.begin(), by.end()) - by.begin();
            for (std::size_t b = 0; b < choice.mBranches.size(); ++b)
            {
                if (b == chosen)
                    continue;
                for (std::size_t g = 0; g < groups.size(); ++g)
                    if (!groups[g].mStarted && groupMatches(choice.mBranches[b], groups[g]))
                        counts[g] = false;
            }
        }

        Result result;
        std::vector<Line> lines(data.mLines.size() + 1);
        for (std::size_t i = 0; i < data.mLines.size(); ++i)
            lines[i].mKey = data.mLines[i].mName;
        for (std::size_t g = 0; g < groups.size(); ++g)
        {
            if (!counts[g])
                continue;
            const Group& group = groups[g];
            const auto line = std::find_if(
                data.mLines.begin(), data.mLines.end(), [&](const Match& match) { return groupMatches(match, group); });
            Line& counted = lines[line - data.mLines.begin()];
            ++counted.mTotal;
            ++result.mTotal;
            if (!group.mStarted)
                counted.mNotStarted.insert(counted.mNotStarted.end(), group.mIds.begin(), group.mIds.end());
            if (group.mFinished)
            {
                ++counted.mFinished;
                ++result.mFinished;
            }
        }
        for (Line& line : lines)
            if (line.mTotal > 0)
                result.mLines.push_back(std::move(line));
        return result;
    }

    int percent(int finished, int total)
    {
        return total > 0 ? finished * 100 / total : 0;
    }
}
