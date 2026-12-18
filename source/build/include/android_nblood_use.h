#pragma once
#include "android_world_tap.h"

// Match the EDuke32 interaction range for Blood on Android.
constexpr int kAndroidBloodUseReach = 1280;

inline void AndroidPrepareBloodTap(AndroidWorldTap &tap)
{
    tap.accepted = false;
    tap.hit.sect = tap.hit.wall = tap.hit.sprite = -1;
}

// A valid scene tap can push the *current* sector without aiming at a
// particular wall. Do not steal sprite/pickup taps or control gestures.
inline bool AndroidTappedBloodCurrentSector(AndroidWorldTap const &tap, int sect)
{
    return tap.useCurrentSector(false, sect >= 0);
}
