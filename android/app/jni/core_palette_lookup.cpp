// Palette table loops from Build palette.cpp; see its copyright and BUILDLIC.TXT.
#include "android_palette_lookup.h"
#include <stddef.h>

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
// OR into the existing bitmap; never clear prior lookup state on reentry.
extern "C" void AndroidPaletteAccumulateFullbright(uint8_t *bits, uint8_t const *palette,
                                                    char const *base, int32_t shades)
{
    for (int32_t color=0; color<255; ++color)
    {
        uint8_t const index=base[color];
        auto const *rgb=palette+index*3;
        if (!(rgb[0]|rgb[1]|rgb[2])) continue;
        // Preserve the native plain-char comparison (including signed-char builds).
        for (size_t offset=color+256, end=256*shades; offset<end; offset+=256)
            if (base[offset]!=index) goto notFullbright;
        bits[color>>3] |= uint8_t(1u<<(color&7));
        notFullbright: ;
    }
}

extern "C" int32_t AndroidPaletteFindRealMaxShade(uint8_t const *bits, uint8_t const *palette,
                                                  char const *base, int32_t shades, uint8_t black)
{
    auto const *blackcolor=palette+black*3;
    int32_t shade;
    for (shade=shades<2 ? 0 : shades-2; shade>0; --shade)
        for (int32_t color=shade*256; color<shade*256+255; ++color)
        {
            uint8_t const index=base[color];
            auto const *rgb=palette+index*3;
            if (!(bits[index>>3] & (1u<<(index&7))) &&
                (blackcolor[0]!=rgb[0] || blackcolor[1]!=rgb[1] || blackcolor[2]!=rgb[2]))
                return shade+1;
        }
    return shade+1;
}

extern "C" void AndroidPaletteFixTransparency(char *const *lookups, int32_t lookupCount,
                                                char *const *blends, int32_t blendCount,
                                                int32_t shades, uint8_t black)
{
    // Preserve pointer iteration and individual write order even for aliases.
    for (int32_t i=0; i<lookupCount; ++i)
        if (auto table=lookups[i])
            for (int32_t j=0; j<shades; ++j) table[(j<<8)+255]=255;
    for (int32_t i=0; i<blendCount; ++i)
        if (auto table=blends[i])
        {
            for (int32_t j=0; j<255; ++j)
            {
                table[(255<<8)+j]=table[(black<<8)+j];
                table[255+(j<<8)]=table[black+(j<<8)];
            }
            table[(255<<8)+255]=table[(black<<8)+black];
        }
}
