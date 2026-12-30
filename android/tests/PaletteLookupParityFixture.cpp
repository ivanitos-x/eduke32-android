#include "android_palette_lookup.h"
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <random>
#include <vector>
#include <algorithm>

// Preserve exact call order as well as result bytes. Each mock matcher has
// its own stateful cache/callback identity, and divscale is called by client.
struct Trace
{
    std::vector<std::array<int32_t,5>> rgb;
    std::vector<std::array<int32_t,2>> scales;
    uint32_t state = 0;
};
static Trace *active[2];
static Trace *dividerTrace;
template<int Owner> static int32_t matcher(int32_t r,int32_t g,int32_t b,int32_t limit,uint8_t const *blacklist)
{
    assert(!blacklist);
    auto &t=*active[Owner];
    t.rgb.push_back({r,g,b,limit,Owner});
    t.state=t.state*1664525u+uint32_t(r+257*g+65537*b+Owner)+1013904223u;
    return (t.state>>24)&255;
}
static int currentOwner;
static int32_t paletteGetClosestColorWithBlacklist(int32_t r,int32_t g,int32_t b,int32_t limit, uint8_t const *blacklist)
{
    return currentOwner ? matcher<1>(r,g,b,limit,blacklist) : matcher<0>(r,g,b,limit,blacklist);
}
static int32_t paletteGetClosestColor(int32_t r,int32_t g,int32_t b)
{
    return paletteGetClosestColorWithBlacklist(r,g,b,255,nullptr);
}
static int32_t divscale16(int32_t i,int32_t d)
{
    // Mock exactly the valid positive denominator contract. A real engine's
    // divisor cache remains native, since the adapter calls this function.
    assert(d>0);
    dividerTrace->scales.push_back({i,d});
    return (int64_t(i)*65536)/d;
}
static int32_t mulscale16(int32_t a,int32_t b)
{
    // Independent arithmetic-floor form (including negative products).
    int64_t x=int64_t(a)*b;
    return x<0 ? -((-x+65535)/65536) : x/65536;
}

static void reference(char **palookup,int32_t palnum,char const *remapbuf,int32_t numshades,
                      uint8_t *palette,uint8_t r,uint8_t g,uint8_t b)
{
    int32_t i,j;
    // Original palette.cpp loops verbatim.
    if ((r|g|b) == 0)
    {
        for (j=0; j<numshades; j++)
            for (i=0; i<256; i++)
            {
                const char *src = palookup[0];
                palookup[palnum][256*j + i] = src[256*j + remapbuf[i]];
            }
    }
    else
    {
        char *ptr2 = palookup[palnum];
        for (i=0; i<numshades; i++)
        {
            int32_t palscale = divscale16(i, numshades-1);
            for (j=0; j<256; j++)
            {
                const char *ptr = (const char *) &palette[remapbuf[j]*3];
                *ptr2++ = paletteGetClosestColor(ptr[0] + mulscale16(r-ptr[0], palscale),
                    ptr[1] + mulscale16(g-ptr[1], palscale),
                    ptr[2] + mulscale16(b-ptr[2], palscale));
            }
        }
    }
}
static void candidate(char **palookup,int32_t palnum,char const *remapbuf,int32_t numshades,
                      uint8_t *palette,uint8_t r,uint8_t g,uint8_t b)
{
    int32_t i;
#include "android_palette_lookup_client.inc"
}

int main()
{
    static_assert(char(255)>0,"original Android compile uses -funsigned-char (MSVC /J)");
    std::mt19937 rng(0x311504);
    unsigned cases=0; uint64_t outputs=0,callbacks=0;
    for (int n : {2,3,7,16,32,64,111,256})
    for (int alias=0; alias<3; ++alias)
    for (int rgb=0; rgb<4; ++rgb)
    for (int seed=0; seed<6; ++seed)
    {
        // Alias 0: separate dest; 1: palnum 0; 2: partly overlapping base/dest.
        const size_t bytes=size_t(n)*256;
        std::vector<char> a(2*bytes+64),b;
        for(auto &x:a)x=char(rng());
        b=a;
        std::array<char,256> remap{};
        for(size_t j=0;j<remap.size();++j)remap[j]=seed==0?(char)j:(seed==1?(char)(255-j):char(rng()));
        uint8_t palette[768];
        for(auto &x:palette)x=uint8_t(rng());
        char *da=a.data()+(alias==0?bytes+32:alias==1?0:13);
        char *db=b.data()+(alias==0?bytes+32:alias==1?0:13);
        char *pa[2]={a.data(),da},*pb[2]={b.data(),db};
        uint8_t r=rgb==0?0:rgb==1?255:uint8_t(rng());
        uint8_t g=rgb==0?0:rgb==2?255:uint8_t(rng());
        uint8_t bl=rgb==0?0:rgb==3?255:uint8_t(rng());
        int owner=seed&1;
        Trace ref[2],newTrace[2];
        for(int i=0;i<2;++i){
            ref[i].state=newTrace[i].state=uint32_t(seed+100*i);
            active[i]=&ref[i];
        }
        currentOwner=owner;dividerTrace=&ref[owner];
        reference(pa,alias==1?0:1,remap.data(),n,palette,r,g,bl);
        for(int i=0;i<2;++i) active[i]=&newTrace[i];
        dividerTrace=&newTrace[owner];
        candidate(pb,alias==1?0:1,remap.data(),n,palette,r,g,bl);
        assert(a==b);
        for(int i=0;i<2;++i){
            assert(ref[i].state==newTrace[i].state);
            assert(ref[i].rgb==newTrace[i].rgb);
            assert(ref[i].scales==newTrace[i].scales);
            callbacks+=ref[i].rgb.size();
        }
        ++cases;outputs+=bytes;
    }
    printf("PASS %u palette lookup cases, %llu output bytes, %llu exact matcher calls (+ divider/cache order and alias canaries)\n",
           cases,(unsigned long long)outputs,(unsigned long long)callbacks);
}