#pragma once

#include "android_menu_runtime.h"
#include "baselayer.h"
#include "build.h"
#include "polymost.h"
#include "polymer.h"

inline int AndroidVideoAnisotropyOptions()
{
    int count = 1;
    while (count < AndroidMenuAnisotropyCount && (1 << count) <= glinfo.maxanisotropy)
        ++count;
    return count;
}

inline int AndroidVideoAnisotropyIndex(int count)
{
    int index = 0;
    while (index + 1 < count && (1 << (index + 1)) <= glanisotropy)
        ++index;
    return index;
}

inline void AndroidVideoApplyTextureFilter()
{
    gltexinvalidatetype(INVALIDATE_ART);
    if (videoGetRenderMode() == REND_POLYMER)
        polymer_texinvalidate();
    gltexapplyprops();
}
