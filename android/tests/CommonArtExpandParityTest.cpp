// The runner injects the actual gloadtile_art branch, brightness and tint functions.
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#ifdef __ANDROID__
#include "android_art_expand.h"
#endif
using std::min;
using bssize_t = intptr_t;
struct coltype { uint8_t r,g,b,a; };
struct palette_t { char r,g,b,f; };
struct vec2_t { int x,y; };
struct { int sf; } picanm[1];
struct { bool bgra; } glinfo{true};
using polytintflags_t = uint16_t;
struct polytint_t { polytintflags_t f; uint8_t r,g,b; } hictinting[2];
int globalnoeffect, gammabrightness, curbrightness=1;
palette_t curpalette[256];
uint8_t britable[2][256], PaletteIndexFullbright[32];
bool bitmap_test(const uint8_t *p,int n) { return p[n>>3] & (1u<<(n&7)); }
#include "colors.inc"

int main(int argc, char **argv)
{
    static_assert(char(255)==255, "match Android -funsigned-char");
    assert(argc==2 || argc==3);
    bool const extended=argc==3;
    auto trace=std::fopen(argv[1],"wb");
    assert(trace);
    constexpr int dapic=0, dapal=0, dashade=1, DAMETH_CLAMPED=1,
                  PICANM_NOFULLBRIGHT_BIT=1, GLOBAL_NO_GL_FULLBRIGHT=1;
    uint8_t rows[512]={}, *palookup[]={rows};
    for(int i=0;i<256;++i)
    {
        curpalette[i]={char(i*31),char(255-i),char(i*7+13),0};
        britable[1][i]=uint8_t((i*i+7)>>8);
        rows[256+i]=uint8_t(i+1); // raw 255 becomes 0, opaque 254 becomes 255
        if(i%3==0) PaletteIndexFullbright[i>>3]|=1u<<(i&7);
    }
    int cases=0;
    auto const sizes=extended
        ? std::vector<vec2_t>{{1,1},{3,5},{5,9},{16,16},{17,9},{1,31},{31,1}}
        : std::vector<vec2_t>{{1,1},{3,5},{1,7},{7,1},{16,16}};
    for(int variant=0;variant<(extended?4:1);++variant)
    for(auto tsiz : sizes)
    for(int options=0;options<128;++options)
    for(int effect=-1;effect<32;++effect)
    {
        if(extended)
        {
            // Every full-size tile exercises all 256 raw values. Remap cases
            // include identity, a permutation, many-to-one, and 255 aliasing.
            // Deterministic pseudo-random palette and brightness values.
            uint32_t random=0x31415926u ^ uint32_t(variant)*0x9e3779b9u ^ uint32_t(options)*257u;
            auto nextByte=[&]() { random ^= random<<13; random ^= random>>17;
                                  random ^= random<<5; return uint8_t(random); };
            std::memset(PaletteIndexFullbright,0,sizeof(PaletteIndexFullbright));
            for(int i=0;i<256;++i)
            {
                curpalette[i]={char(nextByte()),char(nextByte()),char(nextByte()),0};
                britable[1][i]=nextByte();
                rows[256+i]=uint8_t(variant==0?i:variant==1?i*197+31:
                                      variant==2?(i%4)*61:i==255?0:i==254?255:i);
                if(variant==1 || (variant==2 && (i&1)) || (variant==3 && i%3==0))
                    PaletteIndexFullbright[i>>3]|=1u<<(i&7);
            }
        }
        auto siz=tsiz;
        if(options&1)
        {
            for(siz.x=1;siz.x<tsiz.x;siz.x*=2) {}
            for(siz.y=1;siz.y<tsiz.y;siz.y*=2) {}
        }
        int dameth=(options>>1)&1, fullbrightloadingpass=options&4;
        int globalflags=(options>>3)&1, tintpalnum=effect<0 ? -1 : 1;
        picanm[0].sf=(options>>4)&1;
        gammabrightness=options&32;
        globalnoeffect=options&64;
        hictinting[1]={uint16_t((effect&7)|((effect&24)<<3)),17,128,237};
        std::vector<uint8_t> art(tsiz.x*tsiz.y);
        for(size_t i=0;i<art.size();++i)
            art[i]=uint8_t(extended?i*73+((options&8)?254:5):i+((options&8)?254:5));
        uintptr_t waloff[]={uintptr_t(art.data())};
        char hasalpha=0, hasfullbright=0;
        coltype guard{53,72,18,94};
        std::vector<coltype> pixels(siz.x*siz.y+2,guard);
        auto pic=pixels.data()+1;
#include "branch.inc"
        assert(!std::memcmp(&pixels.front(),&guard,4) && !std::memcmp(&pixels.back(),&guard,4));
        std::fwrite(pic,4,siz.x*siz.y,trace);
        std::fputc(hasalpha,trace);
        std::fputc(hasfullbright,trace);
        ++cases;
    }
    std::printf("%d cases\n",cases);
    return std::fclose(trace);
}
