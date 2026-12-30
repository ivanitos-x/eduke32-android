// Palette table loops from Build palette.cpp; see its copyright and BUILDLIC.TXT.
#include "android_palette_lookup.h"

extern "C" void AndroidRemapShadeLookup(char *dest, char const *base, char const *remap, int32_t shadeCount)
{
    // No restrict, temporary row, or bulk copying: palnum 0 may alias base.
    // Match the original increasing index order even for a nonidentity remap.
    for (int32_t shade=0; shade<shadeCount; ++shade)
        for (int32_t index=0; index<256; ++index)
            dest[256*shade+index] = base[256*shade+static_cast<uint8_t>(remap[index])];
}

static inline int32_t interpolate(int32_t channel, int32_t fog, int32_t scale)
{
    return channel + static_cast<int32_t>((int64_t(fog-channel)*scale) >> 16);
}

extern "C" void AndroidShadeFogLookupRow(char *dest, uint8_t const *palette, char const *remap,
                                         uint8_t r, uint8_t g, uint8_t b, int32_t scale,
                                         AndroidPaletteClosestColor match)
{
    // Same order, limits, and nullptr blacklist as paletteGetClosestColor.
    // The callback resolves in the active client (Blood/legacy clients have
    // their own cache and must not use Duke/SW's shared matcher state).
    for (int32_t index=0; index<256; ++index)
    {
        auto const *color = palette + 3*static_cast<uint8_t>(remap[index]);
        dest[index] = static_cast<char>(match(interpolate(color[0],r,scale),
                                             interpolate(color[1],g,scale),
                                             interpolate(color[2],b,scale),255,nullptr));
    }
}