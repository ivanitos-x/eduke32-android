#include "android_texture_prep.h"
#include <stddef.h>
#include <string.h>
#include <algorithm>

namespace {
struct Pixel { uint8_t r, g, b, a; };
static_assert(sizeof(Pixel) == 4 && offsetof(Pixel, a) == 3);
}

extern "C" void EDukeTextureFixTransparency(void *pixels, int32_t width, int32_t height,
                                            int32_t stride, int32_t rows, bool masked, bool clamped)
{
    if (!masked)
        return;

    auto *dapic = static_cast<Pixel *>(pixels);
    int32_t dx = stride - 1, dy = rows - 1;
    if (clamped)
    {
        dx = std::min(dx, width);
        dy = std::min(dy, height);
    }
    else
    {
        width = stride;
        height = rows;
    }
    --width; --height;
    int32_t const naxsiz2 = -stride;
    //Set transparent pixels to average color of neighboring opaque pixels
    //Doing this makes bilinear filtering look much better for masked textures (I.E. sprites)
    for (ptrdiff_t y=dy; y>=0; y--)
    {
        Pixel * wpptr = &dapic[y*stride+dx];

        for (ptrdiff_t x=dx; x>=0; x--,wpptr--)
        {
            if (wpptr->a) continue;

            int r = 0, g = 0, b = 0, j = 0;

            if ((x>     0) && (wpptr[     -1].a)) { r += wpptr[     -1].r; g += wpptr[     -1].g; b += wpptr[     -1].b; j++; }
            if ((x<width) && (wpptr[     +1].a)) { r += wpptr[     +1].r; g += wpptr[     +1].g; b += wpptr[     +1].b; j++; }
            if ((y>     0) && (wpptr[naxsiz2].a)) { r += wpptr[naxsiz2].r; g += wpptr[naxsiz2].g; b += wpptr[naxsiz2].b; j++; }
            if ((y<height) && (wpptr[stride].a)) { r += wpptr[stride].r; g += wpptr[stride].g; b += wpptr[stride].b; j++; }

            switch (j)
            {
            case 1:
                wpptr->r =   r            ; wpptr->g =   g            ; wpptr->b =   b            ; break;
            case 2:
                wpptr->r = ((r   +  1)>>1); wpptr->g = ((g   +  1)>>1); wpptr->b = ((b   +  1)>>1); break;
            case 3:
                wpptr->r = ((r*85+128)>>8); wpptr->g = ((g*85+128)>>8); wpptr->b = ((b*85+128)>>8); break;
            case 4:
                wpptr->r = ((r   +  2)>>2); wpptr->g = ((g   +  2)>>2); wpptr->b = ((b   +  2)>>2); break;
            }
        }
    }
}

extern "C" void EDukeTextureConvertArtRGB(void *pixels, const uint8_t *indices, const uint8_t *palette,
                                          int32_t stride, int32_t width, int32_t height)
{
    auto *pic = static_cast<Pixel *>(pixels);
    for (ptrdiff_t y = 0; y < height; ++y)
    {
        Pixel * const picrow = &pic[stride * y];

        for (ptrdiff_t x = 0; x < width; ++x)
        {
            uint8_t index = indices[height * x + y];

            if (index == 255)
                continue;

            index *= 3;

            // pic is BGRA
            picrow[x].r = palette[index+2];
            picrow[x].g = palette[index+1];
            picrow[x].b = palette[index];
            picrow[x].a = 255;
        }
    }
}

extern "C" void EDukeTexturePrepareReplacement(void *pixels, int32_t width, int32_t height,
                                               int32_t stride, int32_t rows, bool wrap, bool swapRB)
{
    auto *pic = static_cast<Pixel *>(pixels);
    if (wrap)
    {
        if (stride > width)
        {
            for (int32_t y = 0, *lptr = reinterpret_cast<int32_t *>(pic); y < height; y++, lptr += stride)
                memcpy(&lptr[width], lptr, (stride - width) << 2);
        }
        if (rows > height)
            memcpy(&pic[stride * height], pic, (rows - height) * stride << 2);
    }
    if (swapRB)
    {
        for (ptrdiff_t i = stride * rows, j = 0; j < i; j++)
            std::swap(pic[j].r, pic[j].b);
    }
}
