#include "android_palette_lookup.h"
#include <array>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <algorithm>

// Original pinned palettePostLoadTables and mask loops, with local fixture state.
static void referenceFull(uint8_t *bits, const uint8_t *palette, const char *palookup0, int numshades)
{
    for (int c = 0; c < 255; ++c)
    {
        uint8_t const index = palookup0[c];
        auto const *color = &palette[index*3];
        if (color[0] == 0 && color[1] == 0 && color[2] == 0) continue;
        for (size_t s = c + 256, s_end = 256*numshades; s < s_end; s += 256)
            if (palookup0[s] != index) goto PostLoad_NotFullbright;
        bits[c>>3] |= uint8_t(1u<<(c&7));
        PostLoad_NotFullbright: ;
    }
}
static int referenceMax(const uint8_t *bits, const uint8_t *palette, const char *palookup0, int numshades, uint8_t blackcol)
{
    uint8_t const * const blackcolor = &palette[blackcol*3];
    size_t s;
    for (s = numshades < 2 ? 0 : numshades-2; s > 0; --s)
        for (size_t c = s*256, c_end = c+255; c < c_end; ++c)
        {
            uint8_t const index = palookup0[c];
            uint8_t const * const color = &palette[index*3];
            if (!(bits[index>>3] & (1u<<(index&7))) && memcmp(blackcolor, color, 3)) goto PostLoad_FoundShade;
        }
    PostLoad_FoundShade: ;
    return int(s+1);
}
static void referenceMask(std::array<char*,7> palookup, std::array<char*,7> blendtable, int numshades, uint8_t blackcol)
{
    for (auto thispalookup : palookup)
    {
        if (thispalookup == nullptr) continue;
        for (int j=0; j<numshades; j++) thispalookup[(j<<8) + 255] = 255;
    }
    for (auto transluc : blendtable)
    {
        if (transluc == nullptr) continue;
        for (int j=0; j<255; j++)
        {
            transluc[(255<<8) + j] = transluc[(blackcol<<8) + j];
            transluc[255 + (j<<8)] = transluc[blackcol + (j<<8)];
        }
        transluc[(255<<8) + 255] = transluc[(blackcol<<8) + blackcol];
    }
}
static uint32_t seed=0x19e7f3ab;
static uint32_t rnd(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
int main()
{
    unsigned long long digest=0; int checks=0;
    const int counts[]={0,1,2,3,32,64,128,256,511};
    for (int trial=0; trial<2304; ++trial)
    {
        int const shades=counts[trial%9]; uint8_t const black=uint8_t(trial/9);
        std::array<uint8_t,768> palette{}; std::array<uint8_t,32> a{}, b{};
        for(auto &x:palette) x=trial%5 ? uint8_t(rnd()) : 0;
        for(auto &x:a)x=trial%3 ? uint8_t(rnd()) : 0; b=a;
        std::vector<char> table(size_t(std::max(shades,1))*256);
        for(auto &x:table)x=char(rnd());
        if(trial%2) for(int s=1;s<shades;++s) for(int i=0;i<256;++i) if(i%3) table[s*256+i]=table[i];
        // NBlood native duke64 guard stays outside the common transform.
        bool const duke64=trial%7==0; if(!duke64){referenceFull(a.data(),palette.data(),table.data(),shades);AndroidPaletteAccumulateFullbright(b.data(),palette.data(),table.data(),shades);}
        assert(a==b); assert(referenceMax(a.data(),palette.data(),table.data(),shades,black)==AndroidPaletteFindRealMaxShade(b.data(),palette.data(),table.data(),shades,black));
        // Reentry must accumulate, not clear prior bits. Vary source bytes.
        for(int i=0;i<256;i+=3)table[i]=char(rnd());
        referenceFull(a.data(),palette.data(),table.data(),shades);AndroidPaletteAccumulateFullbright(b.data(),palette.data(),table.data(),shades);assert(a==b);
        for(auto x:b) digest=digest*131+x; ++checks;
    }
    for(int black=0;black<256;++black) for(int trial=0;trial<4;++trial)
    {
        // Whole backing arenas compared, including offset overlaps, aliases, nulls and guards.
        std::vector<char> a(3*65536+1024); for(auto &x:a)x=char(rnd()); auto b=a;
        auto pointers=[&](auto &v){ auto *p=v.data()+32;return std::array<char*,7>{nullptr,p,p+65536,p,p+512,p+131072,p+trial*32};};
        auto blends=[&](auto &v){auto *p=v.data()+32;return std::array<char*,7>{p+65536,nullptr,p,p+512,p,p+131072,p+trial*32};};
        auto al=pointers(a),ab=blends(a),bl=pointers(b),bb=blends(b);
        referenceMask(al,ab,trial==0?0:32*trial,uint8_t(black));
        AndroidPaletteFixTransparency(bl.data(),int(bl.size()),bb.data(),int(bb.size()),trial==0?0:32*trial,uint8_t(black));
        assert(a==b); digest=digest*131+uint8_t(b[65536+black]); ++checks;
    }
    std::printf("Palette fullbright/max/mask parity: %d complete cases, digest %016llx, char signed=%d\n",checks,digest,int(char(-1)<0));
}
