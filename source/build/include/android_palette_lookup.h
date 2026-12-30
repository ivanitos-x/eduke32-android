#pragma once

#include <stdint.h>

// Cold palette generation only. The caller owns all buffers, aliases, lookup
// state, and the closest-color cache. Keep the caller's fixed-point divider.
using AndroidPaletteClosestColor = int32_t (*)(int32_t, int32_t, int32_t, int32_t, uint8_t const *);
extern "C" void AndroidRemapShadeLookup(char *dest, char const *base, char const *remap, int32_t shadeCount);
extern "C" void AndroidShadeFogLookupRow(char *dest, uint8_t const *palette, char const *remap,
                                         uint8_t r, uint8_t g, uint8_t b, int32_t scale,
                                         AndroidPaletteClosestColor match);