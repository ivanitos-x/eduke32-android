#pragma once

#include "android_menu_runtime.h"
#include <baselayer.h> // Each engine supplies its own frame timing implementation.

inline void AndroidVideoApplyFrameLimit()
{
    g_frameDelay = calcFrameDelay(r_maxfps);
    AndroidMenuSelectFrameRate(r_maxfps);
}
