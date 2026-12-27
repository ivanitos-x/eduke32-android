#ifndef SOFTSURFACE_BLIT_H_
#define SOFTSURFACE_BLIT_H_

#include <stddef.h>
#include <stdint.h>

struct SoftsurfaceBlitContext
{
    uint8_t const *pixels;
    uint16_t const *columns;
    uint32_t const *palette;
    size_t sourcePitch;
    uint32_t sourceHeight;
    uint32_t destWidth;
    uint32_t destHeight;
    uint32_t verticalScale16;
};

extern "C" void EDukeSoftsurfaceBlit(SoftsurfaceBlitContext const *context, void *dest,
                                     uint32_t destBpp, size_t destPitch);

#endif
