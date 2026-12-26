#pragma once
#include <stdint.h>

// One tightly packed column-major ART tile and its padded texture. Each padded
// dimension is at most twice the source dimension. All storage belongs to the caller.
enum { ANDROID_ART_ALPHA = 1, ANDROID_ART_FULLBRIGHT = 2 };
extern "C" unsigned AndroidTexture_expandArt(
    uint8_t const *art, int width, int height, void *output, int stridePixels, int rows,
    uint8_t const remap[256], uint8_t const rgb[256][3], uint8_t const fullbright[32],
    bool clamp, bool allowFullbright, bool fullbrightOnly);
