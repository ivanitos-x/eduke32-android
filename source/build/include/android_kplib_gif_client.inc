// The GIF owner retains the original scratch allocation and lifetime.
#include "android_kplib_simple.h"
static int32_t kgifrend(const char *buf, int32_t length, intptr_t out, int32_t stride, int32_t width, int32_t height)
{
    return AndroidKpRenderGif({palcol, &paleng, &kcoltype, &bitdepth}, {prefix, suffix, filbuffer, tempstack}, buf, length, out, stride, width, height);
}
