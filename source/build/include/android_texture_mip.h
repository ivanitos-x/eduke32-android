#pragma once
#include <stdint.h>

// Caller owns width * height tightly packed RGBA/BGRA pixels. The next
// level overwrites the prefix, with each dimension floor-halved down to 1.
extern "C" void AndroidTexture_mipRGBA8(void *pixels, int32_t width, int32_t height);
