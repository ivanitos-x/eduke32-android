#include "android_art_expand.h"
#include <stddef.h>

unsigned AndroidTexture_expandArt(
    uint8_t const *art, int width, int height, void *output, int stridePixels, int rows,
    uint8_t const remap[256], uint8_t const rgb[256][3], uint8_t const fullbright[32],
    bool clamp, bool allowFullbright, bool fullbrightOnly)
{
    unsigned flags = 0;
    auto dst = static_cast<uint8_t *>(output);
    for (int y = 0; y < rows; ++y)
    {
        int const sy = y < height ? y : y - height;
        for (int x = 0; x < stridePixels; ++x, dst += 4)
        {
            if (clamp && (x >= width || y >= height))
            {
                dst[0] = dst[1] = dst[2] = dst[3] = 0;
                continue; // padding alone never sets the texture's alpha flag
            }

            int const sx = x < width ? x : x - width;
            auto const raw = art[size_t(sx) * height + sy];
            auto const index = remap[raw];
            bool const bright = (fullbright[index >> 3] & (1u << (index & 7))) != 0;
            bool const transparent = raw == 255 || (fullbrightOnly && !bright);
            if (transparent)
                flags |= ANDROID_ART_ALPHA;
            if (!fullbrightOnly && allowFullbright && bright)
                flags |= ANDROID_ART_FULLBRIGHT;

            dst[0] = rgb[index][2];
            dst[1] = rgb[index][1];
            dst[2] = rgb[index][0];
            dst[3] = transparent ? 0 : 255;
        }
    }
    return flags;
}
