#ifndef GAME_MWMECHANICS_MAGICKAREGENERATION_H
#define GAME_MWMECHANICS_MAGICKAREGENERATION_H

#include <algorithm>

namespace MWMechanics
{
    /// The player's magicka after some seconds of play, with the "magicka regeneration time" setting, which is how many
    /// seconds an empty pool takes to fill. At 0, none comes back. It stops at the maximum, and magicka already above
    /// that is unchanged. Stunted Magicka stops it, as it stops magicka coming back from sleep, so the Atronach
    /// birthsign keeps its drawback.
    inline float regenerateMagicka(float current, float maximum, float seconds, int secondsToFill, bool stunted)
    {
        if (secondsToFill <= 0 || stunted || current >= maximum)
            return current;
        return std::min(maximum, current + maximum * seconds / static_cast<float>(secondsToFill));
    }
}

#endif
