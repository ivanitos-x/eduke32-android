#pragma once
#include "android_menu_runtime.h"
#include <cstdio>
#include <cmath>
#include <algorithm>

namespace
{
// Native menu-only choice state. Preserve a custom positive stored FPS value
// even when it is not among this device's currently advertised refresh modes.
struct NBloodFrameLimitChoices
{
    static constexpr int capacity = AndroidMenuFrameLimits::MaxRates + 2;
    int values[capacity]{60, -2};
    char labels[capacity][16]{};
    const char *names[capacity]{"60 FPS", "UNLIMITED"};
    int count = 2;

    int read(int stored)
    {
        AndroidMenuFrameLimits common;
        common.read();
        int const current = stored > 0 || stored == -2 ? stored : AndroidMenuCurrentRefreshRate();
        int n = common.rateCount;
        for (int i = 0; i < n; ++i) values[i] = common.values[i];
        int selected = -1;
        for (int i = 0; i < n; ++i)
            if (values[i] == current) selected = i;
        if (current > 0 && selected < 0)
        {
            int at = 0;
            while (at < n && values[at] < current) ++at;
            for (int i = n; i > at; --i) values[i] = values[i-1];
            values[at] = current;
            selected = at;
            ++n;
        }
        for (int i = 0; i < n; ++i)
        {
            std::snprintf(labels[i], sizeof(labels[i]), "%d FPS", values[i]);
            names[i] = labels[i];
        }
        values[n] = -2;
        names[n] = "UNLIMITED";
        count = n + 1;
        return selected >= 0 ? selected : n;
    }
};

// The three native Mouse Setup rows all have integral endpoints and unit step.
// Only the menu display/interaction calls this; never rescale or rewrite stored input on read.
inline float NBloodSnapMenuSensitivity(float value, float low, float high)
{
    if (!std::isfinite(value)) return low;
    return std::clamp(std::round(value), low, high);
}
}
