#pragma once

#include <stdint.h>

namespace AndroidPauseOwnership
{
// The ownership flag is game-local: Android resume must not clear a pause
// that the player already owned. Preserve callback order even for duplicate
// lifecycle events, since each native client controls its own audio policy.
inline void apply(int paused, int &owned, int16_t &gamePause,
                  void (*closePerformance)(), void (*pauseSounds)(bool),
                  void (*pauseMusic)(bool))
{
    if (paused) closePerformance();
    if (paused && !owned && !gamePause)
    {
        gamePause = 1;
        owned = 1;
    }
    else if (!paused && owned)
    {
        gamePause = 0;
        owned = 0;
    }

    bool const shouldPause = gamePause != 0;
    pauseSounds(shouldPause);
    pauseMusic(shouldPause);
}
}
