#pragma once
#include <stddef.h>
#include <stdint.h>

// CPU-only screenshot conversion. Buffer ownership, dimensions, GL readback,
// VFS, the PNG encoder and filename allocation are all client-local.
extern "C" void EDukeScreenshotSwapRB(uint8_t *pixels, int32_t byteCount);
extern "C" void EDukeScreenshotFlipRows(uint8_t *pixels, uint8_t *scratch, int32_t pitch, int32_t height);
extern "C" void EDukeScreenshotPaletteRGB(uint8_t *rgb, uint8_t const *palette, size_t stride, int32_t inverse);
