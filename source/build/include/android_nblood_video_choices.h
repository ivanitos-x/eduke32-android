#pragma once
#include "android_menu_runtime.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
struct NBloodAnisotropyChoices
{
    static constexpr int capacity = AndroidMenuAnisotropyCount + 2;
    int values[capacity]{};
    const char *names[capacity]{};
    char customLabel[16]{};
    int count=0, selected=0, limit=1;

    static int hardwareLimit(float maxAniso)
    {
        return std::isfinite(maxAniso) ? int(std::clamp(maxAniso,1.f,16.f)) : 1;
    }
    void read(int stored, float maxAniso)
    {
        limit=hardwareLimit(maxAniso);
        int const effective=std::clamp(stored,1,limit);
        count=0; selected=0;
        // Native glbuild clamps legacy zero to one, not maximum anisotropy.
        // Display it distinctly only while it is the existing stored setting.
        if (stored==0) { values[count]=0;names[count++]="Off (legacy)"; }
        for (int i=0;i<AndroidMenuAnisotropyCount;++i)
        {
            int const value=1<<i;
            if (value>limit) break;
            if (stored!=0 && value==effective) selected=count;
            values[count]=value;names[count++]=AndroidMenuAnisotropyName(i);
        }
        // Preserve a native non-power-of-two effective value (including a
        // nonstandard hardware limit) instead of silently displaying another value.
        if (stored!=0 && values[selected]!=effective)
        {
            int at=0;
            while (at<count && values[at]<effective) ++at;
            for (int i=count;i>at;--i) { values[i]=values[i-1];names[i]=names[i-1]; }
            std::snprintf(customLabel,sizeof(customLabel),"%dx",effective);
            values[at]=effective;names[at]=customLabel;selected=at;++count;
        }
    }
};
}
