#pragma once

#include <stdint.h>

// Cold palette generation only. The caller owns all buffers, aliases, lookup
// state, and the closest-color cache. Keep the caller's fixed-point divider.
using AndroidPaletteClosestColor = int32_t (*)(int32_t, int32_t, int32_t, int32_t, uint8_t const *);
extern "C" void AndroidRemapShadeLookup(char *dest, char const *base, char const *remap, int32_t shadeCount);
extern "C" void AndroidShadeFogLookupRow(char *dest, uint8_t const *palette, char const *remap,
                                         uint8_t r, uint8_t g, uint8_t b, int32_t scale,
                                         AndroidPaletteClosestColor match);
// Cold post-load transforms. All mutable storage remains with its client.
extern "C" void AndroidPaletteAccumulateFullbright(uint8_t *bits, uint8_t const *palette,
                                                    char const *base, int32_t shades);
extern "C" int32_t AndroidPaletteFindRealMaxShade(uint8_t const *bits, uint8_t const *palette,
                                                  char const *base, int32_t shades, uint8_t black);
extern "C" void AndroidPaletteFixTransparency(char *const *lookups, int32_t lookupCount,
                                                char *const *blends, int32_t blendCount,
                                                int32_t shades, uint8_t black);
// Stream and allocation operations stay with the active client. The read
// callback returns true on failure (the original kread_and_test convention).
using AndroidPaletteReadFailed = bool (*)(void *, void *, int32_t);
using AndroidPaletteReservedLookup = void (*)(int32_t);
using AndroidPaletteMakeLookup = void (*)(int32_t, const char *, uint8_t, uint8_t, uint8_t, char);
using AndroidPaletteFreeLookup = void (*)(int32_t);
extern "C" int32_t AndroidPaletteLoadLookups(void *readContext, int32_t reservedStart,
                                             AndroidPaletteReadFailed read, AndroidPaletteReservedLookup reserved,
                                             AndroidPaletteMakeLookup make);
extern "C" void AndroidPaletteSetupDefaultFog(char *const *lookups, AndroidPaletteMakeLookup make);
extern "C" void AndroidPaletteNormalizeLookups(char *const *lookups, int32_t count, int32_t shades,
                                                AndroidPaletteFreeLookup release, AndroidPaletteMakeLookup make);
