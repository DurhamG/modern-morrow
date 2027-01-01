#include "magickaregenerationchoices.hpp"

#include <components/l10n/manager.hpp>

#include "../mwbase/environment.hpp"

namespace MWGui
{
    std::string magickaRegenerationText(int seconds)
    {
        L10n::Manager& l10n = *MWBase::Environment::get().getL10nManager();
        if (seconds <= 0)
            return l10n.getContext("Interface")->formatMessage("Off", {}, {});
        return l10n.getContext("OMWEngine")->formatMessage("MagickaRegenerationSeconds", { "seconds" }, { seconds });
    }
}
