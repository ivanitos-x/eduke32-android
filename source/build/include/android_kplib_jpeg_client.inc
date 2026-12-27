// Keep JPEG decoder, rasterizer, allocator and callback client-local.
#include "android_kplib_jpeg.h"
static void invdct8x8(int32_t *dc,uint8_t dcflag)
{
    AndroidKpJpegIDCT(dc,dcflag);
}
