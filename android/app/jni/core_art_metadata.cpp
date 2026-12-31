#include "android_art_metadata.h"
#include <string.h>

static inline uint32_t readLE32(const uint8_t *p)
{
    return uint32_t(p[0]) | (uint32_t(p[1])<<8) | (uint32_t(p[2])<<16) | (uint32_t(p[3])<<24);
}
extern "C" int AndroidArtDecodeHeader(const uint8_t *header, uint32_t maxTiles,
                                      int32_t *start, int32_t *end, int32_t *count)
{
    if (readLE32(header) != 1) return 1;
    const uint32_t a = readLE32(header+8), b = readLE32(header+12);
    memcpy(start, &a, sizeof(a));
    memcpy(end, &b, sizeof(b));
    if (a >= maxTiles || b >= maxTiles || *end < *start) return 2;
    *count = *end - *start + 1;
    return 0;
}
extern "C" AndroidArtAnimation AndroidArtDecodeAnimation(uint32_t word)
{
    return {uint8_t(word&63), uint8_t(word>>8), uint8_t(word>>16),
            uint8_t(((word>>24)&15)|(word&192)), uint8_t(word>>28)};
}
