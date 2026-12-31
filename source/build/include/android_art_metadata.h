#pragma once
#include <stdint.h>

// The caller owns ART buffers, file bounds, tile limits and diagnostics.
// Version failure leaves all outputs untouched; range failure writes the
// decoded endpoints but does not write the derived count (native contract).
extern "C" int AndroidArtDecodeHeader(const uint8_t *header, uint32_t maxTiles,
                                      int32_t *start, int32_t *end, int32_t *count);
struct AndroidArtAnimation { uint8_t num, xofs, yofs, sf, extra; };
extern "C" AndroidArtAnimation AndroidArtDecodeAnimation(uint32_t picanmdisk);
