#include "android_screenshot_raster.h"
#include <cstring>

extern "C" void EDukeScreenshotSwapRB(uint8_t *pixels, int32_t byteCount)
{
    for (int32_t i = 0; i < byteCount; i += 3)
    {
        uint8_t const red = pixels[i];
        pixels[i] = pixels[i+2];
        pixels[i+2] = red;
    }
}

extern "C" void EDukeScreenshotFlipRows(uint8_t *pixels, uint8_t *scratch, int32_t pitch, int32_t height)
{
    for (int32_t i = 0, rows = height >> 1; i < rows; ++i)
    {
        uint8_t * const top = pixels+i*pitch;
        uint8_t * const bottom = pixels+(height-i-1)*pitch;
        std::memcpy(scratch, top, pitch);
        std::memcpy(top, bottom, pitch);
        std::memcpy(bottom, scratch, pitch);
    }
}

extern "C" void EDukeScreenshotPaletteRGB(uint8_t *rgb, uint8_t const *palette, size_t stride, int32_t inverse)
{
    for (size_t i = 0; i < 256; ++i)
    {
        uint8_t const * const src = palette+i*stride;
        uint8_t * const dest = rgb+3*i;
        if (inverse)
            for (int j = 0; j < 3; ++j) dest[j] = 255 - src[j];
        else
            std::memcpy(dest, src, 3);
    }
}
