#pragma once
#include <stddef.h>
#include <stdint.h>

// Legacy Build walls index column-major ART using a power-of-two row period.
// The final column can spill beyond the tile; explicitly wrap that spill to
// the beginning of this tile, never read adjacent virtual-cache storage.
static inline size_t legacyNpotArtIndex(size_t x, size_t y, size_t width, size_t height)
{
    return (x * height + y) % (width * height);
}

static inline void legacyNpotExpandArt(uint8_t *out, const uint8_t *art, size_t width, size_t height, size_t period)
{
    for (size_t y=0; y<period; ++y)
        for (size_t x=0; x<width; ++x)
            out[y*width+x] = art[legacyNpotArtIndex(x,y,width,height)];
}
