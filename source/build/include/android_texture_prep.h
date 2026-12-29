#pragma once
#include <stdint.h>

// Cold CPU texture preparation. Pixel storage, palette, and policy are caller-owned.
#ifdef __cplusplus
extern "C" {
#endif
void EDukeTextureFixTransparency(void *pixels, int32_t width, int32_t height,
                                 int32_t stride, int32_t rows, bool masked, bool clamped);
void EDukeTextureConvertArtRGB(void *pixels, const uint8_t *indices, const uint8_t *palette,
                               int32_t stride, int32_t width, int32_t height);
void EDukeTexturePrepareReplacement(void *pixels, int32_t width, int32_t height,
                                    int32_t stride, int32_t rows, bool wrap, bool swapRB);
#ifdef __cplusplus
}
#endif
