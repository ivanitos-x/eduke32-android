// Included by each engine's KPLIB owner, preserving its local metadata.
#include "android_kplib_simple.h"
static int32_t ktgarend(const char *buf, int32_t length, intptr_t out, int32_t stride, int32_t width, int32_t height)
{
    return AndroidKpRenderTga({palcol, &paleng, &kcoltype, &bitdepth}, buf, length, out, stride, width, height);
}
static int32_t kbmprend(const char *buf, int32_t length, intptr_t out, int32_t stride, int32_t width, int32_t height)
{
    return AndroidKpRenderBmp({palcol, &paleng, &kcoltype, &bitdepth}, buf, length, out, stride, width, height);
}
static int32_t kpcxrend(const char *buf, int32_t length, intptr_t out, int32_t stride, int32_t width, int32_t height)
{
    return AndroidKpRenderPcx({palcol, &paleng, &kcoltype, &bitdepth}, buf, length, out, stride, width, height);
}
