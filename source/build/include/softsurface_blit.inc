#include "softsurface_blit.h"

#include <string.h>

namespace
{
template <typename Pixel>
Pixel softsurfacePalettePixel(uint32_t const *palette, uint8_t index)
{
    Pixel pixel;
    memcpy(&pixel, palette + index, sizeof(pixel));
    return pixel;
}

#define BLIT(x) pDst[x] = softsurfacePalettePixel<Pixel>(context.palette, pSrc[pScanPos[x]])
#define BLIT2(x) BLIT(x); BLIT(x+1)
#define BLIT4(x) BLIT2(x); BLIT2(x+2)
#define BLIT8(x) BLIT4(x); BLIT4(x+4)
#define BLIT16(x) BLIT8(x); BLIT8(x+8)
#define BLIT32(x) BLIT16(x); BLIT16(x+16)
#define BLIT64(x) BLIT32(x); BLIT32(x+32)

template <typename Pixel>
void softsurfaceBlitRows(SoftsurfaceBlitContext const &context, void *dest, size_t pitch)
{
    uint64_t const rowBytes = uint64_t(context.destWidth) * sizeof(Pixel);
    if (rowBytes > SIZE_MAX)
        return;
    if (!pitch)
        pitch = size_t(rowBytes);
    if (pitch < rowBytes || pitch % alignof(Pixel) || pitch > SIZE_MAX / context.destHeight)
        return;

    auto row = static_cast<uint8_t *>(dest);
    auto pSrc = context.pixels;
    uint32_t remainder = 0;
    for (uint32_t y = 0; y < context.sourceHeight; ++y, pSrc += context.sourcePitch)
    {
        auto pDst = reinterpret_cast<Pixel *>(row);
        auto pScanPos = context.columns;
        auto const pScanEnd = pDst + context.destWidth;
        while (pScanEnd - pDst >= 64)
        {
            BLIT64(0);
            pDst += 64;
            pScanPos += 64;
        }
        while (pDst < pScanEnd)
        {
            BLIT(0);
            ++pDst;
            ++pScanPos;
        }

        uint64_t const scaled = uint64_t(context.verticalScale16) + remainder;
        remainder = uint32_t(scaled & 0xffff);
        auto const firstRow = row;
        row += pitch;
        for (uint32_t copies = uint32_t(scaled >> 16) - 1; copies; --copies, row += pitch)
            memcpy(row, firstRow, size_t(rowBytes));
    }
}

#undef BLIT64
#undef BLIT32
#undef BLIT16
#undef BLIT8
#undef BLIT4
#undef BLIT2
#undef BLIT

void softsurfaceBlit(SoftsurfaceBlitContext const &context, void *dest, uint32_t destBpp, size_t destPitch)
{
    if (!dest || !context.pixels || !context.columns || !context.palette ||
        !context.sourceHeight || !context.destWidth || !context.destHeight || !context.sourcePitch ||
        context.verticalScale16 < 65536 || context.sourcePitch > SIZE_MAX / context.sourceHeight ||
        (uint64_t(context.sourceHeight) * context.verticalScale16 >> 16) > context.destHeight)
        return;

    switch (destBpp)
    {
    case 15:
    case 16:
        softsurfaceBlitRows<uint16_t>(context, dest, destPitch);
        break;
    case 24:
    case 32:
        softsurfaceBlitRows<uint32_t>(context, dest, destPitch);
        break;
    }
}
}
