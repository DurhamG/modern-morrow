#include "textfit.hpp"

#include <vector>

namespace MWGui::TextFit
{
    namespace
    {
        // Whether a byte starts a UTF-8 character, rather than continuing one.
        bool startsCharacter(char byte)
        {
            return (static_cast<unsigned char>(byte) & 0xC0) != 0x80;
        }
    }

    std::string shorten(std::string_view text, int width, const std::function<int(std::string_view)>& measure)
    {
        if (measure(text) <= width)
            return std::string(text);
        constexpr std::string_view ellipsis = "...";
        // The places the text can be cut, after each whole character.
        std::vector<std::size_t> cuts;
        for (std::size_t i = 1; i < text.size(); ++i)
            if (startsCharacter(text[i]))
                cuts.push_back(i);
        const auto withEllipsis = [&](std::size_t length) {
            std::string_view start = text.substr(0, length);
            while (!start.empty() && start.back() == ' ')
                start.remove_suffix(1);
            return std::string(start) + std::string(ellipsis);
        };
        // The longest start that fits, found by halving the range of cuts, since a longer start is never narrower.
        std::size_t low = 0;
        std::size_t high = cuts.size();
        while (low < high)
        {
            const std::size_t middle = (low + high + 1) / 2;
            if (measure(withEllipsis(cuts[middle - 1])) <= width)
                low = middle;
            else
                high = middle - 1;
        }
        return low == 0 ? std::string(ellipsis) : withEllipsis(cuts[low - 1]);
    }

    std::string shortenKeepingEnd(
        std::string_view text, std::size_t kept, int width, const std::function<int(std::string_view)>& measure)
    {
        kept = std::min(kept, text.size());
        if (kept == 0)
            return shorten(text, width, measure);
        const std::string end(text.substr(text.size() - kept));
        const std::string start
            = shorten(text.substr(0, text.size() - kept), width, [&](std::string_view candidate) {
                  return measure(std::string(candidate) + end);
              });
        if (measure(start + end) <= width)
            return start + end;
        std::string_view endAlone = end;
        while (!endAlone.empty() && endAlone.front() == ' ')
            endAlone.remove_prefix(1);
        return shorten(endAlone, width, measure);
    }
}
