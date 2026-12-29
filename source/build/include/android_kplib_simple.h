// Caller-owned KPLIB legacy metadata and palette. No VFS, heap or GL state.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct AndroidKpSimpleState {
    int32_t *palette; // 256 entries
    int32_t *paletteLength;
    int8_t *colorType;
    int8_t *bitDepth;
} AndroidKpSimpleState;
void AndroidKpGetDim(const char *buf, int32_t length, int32_t *width, int32_t *height, int32_t enableCel, int32_t enableDds);
int32_t AndroidKpRenderTga(AndroidKpSimpleState state, const char *buf, int32_t length, intptr_t out, int32_t stride, int32_t width, int32_t height);
int32_t AndroidKpRenderBmp(AndroidKpSimpleState state, const char *buf, int32_t length, intptr_t out, int32_t stride, int32_t width, int32_t height);
int32_t AndroidKpRenderPcx(AndroidKpSimpleState state, const char *buf, int32_t length, intptr_t out, int32_t stride, int32_t width, int32_t height);
typedef struct AndroidKpGifScratch {
    int32_t *prefix; // 4100 entries
    uint8_t *suffix; // 4100 entries
    uint8_t *filbuffer; // 768 entries
    uint8_t *tempstack; // 4096 entries
} AndroidKpGifScratch;
int32_t AndroidKpRenderGif(AndroidKpSimpleState state, AndroidKpGifScratch scratch, const char *buf, int32_t length, intptr_t out, int32_t stride, int32_t width, int32_t height);
#ifdef __cplusplus
}
#endif
