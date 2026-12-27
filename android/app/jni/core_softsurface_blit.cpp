#include "softsurface_blit.inc"

extern "C" void EDukeSoftsurfaceBlit(SoftsurfaceBlitContext const *context, void *dest,
                                     uint32_t destBpp, size_t destPitch)
{
    if (context)
        softsurfaceBlit(*context, dest, destBpp, destPitch);
}
