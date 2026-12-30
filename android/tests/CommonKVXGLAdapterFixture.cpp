// Cold GL loader parity against source-extracted native loaders. No game assets.
#define main rawDecoderFixtureMain
#include "CommonKVXDecoderParityTest.cpp"
#undef main

#include <cstdlib>
#include <cstring>
#include <tuple>

using vec3_t = struct { int32_t x, y, z; };
static vec3_t voxsiz{};
static struct { float x,y,z; } voxpiv{};
static int32_t yzsiz=0, vcolhashsizm1=0, vnum=0, vmax=0;
static int32_t *vbit=nullptr, *vcolhashead=nullptr, *vcol=nullptr;
static std::vector<std::array<int32_t,2>> ranges;
static std::vector<std::array<int32_t,4>> colors;
static int openCount=0, liveAlloc=0;
static Bytes const *source=nullptr;
static size_t cursor=0;
static bool shortRead=false;
static bool missing=false;

#define B_BIG_ENDIAN 0
#define B_LITTLE16(a) (a)
#define B_LITTLE32(a) (a)
#define Bmemcpy std::memcpy
#define DO_FREE_AND_NULL(x) do {Xfree(x); (x)=nullptr;} while(0)
using bssize_t = ptrdiff_t;
using buildvfs_kfd = int;
static constexpr int buildvfs_kfd_invalid=-1;

static void *Xmalloc(size_t n)
{
    auto p=std::malloc(n?n:1);
    assert(p); ++liveAlloc;
    return p;
}
static void Xfree(void *p)
{
    if(p) { --liveAlloc; std::free(p); }
}
static int kopen4load(char const *,int)
{
    if(missing) return buildvfs_kfd_invalid;
    assert(!openCount && source); ++openCount; cursor=0; return 1;
}
static int32_t kfilelength(int) { return int32_t(source->size()); }
static int32_t ktell(int) { return int32_t(cursor); }
static int32_t klseek(int,int32_t offset,int whence)
{
    int32_t base=whence==SEEK_CUR?int32_t(cursor):whence==SEEK_END?int32_t(source->size()):0;
    int32_t const next=base+offset;
    assert(next>=0 && size_t(next)<=source->size());
    cursor=size_t(next); return next;
}
static int32_t kread(int,void *dst,size_t n)
{
    assert(openCount==1);
    n=std::min(n,source->size()-cursor);
    if(shortRead && n) --n;
    std::memcpy(dst,source->data()+cursor,n);
    cursor+=n; return int32_t(n);
}
static void kclose(int) { assert(openCount==1); --openCount; }
static void alloc_vbit()
{
    assert(!vbit); yzsiz=voxsiz.y*voxsiz.z;
    vbit=static_cast<int32_t *>(Xmalloc(4));
}
static void alloc_vcolhashead()
{
    assert(!vcolhashead); vcolhashead=static_cast<int32_t *>(Xmalloc(4));
}
static void setzrange1(int32_t *p,int32_t a,int32_t b)
{
    assert(p==vbit);
    ranges.push_back({a,b});
}
static void putvox(int32_t x,int32_t y,int32_t z,int32_t c)
{
    colors.push_back({x,y,z,c});
}
static void read_pal(int fil,int32_t pal[256])
{
    klseek(fil,-768,SEEK_END);
    for(uint32_t i=0;i<256;++i)
    {
        uint8_t c[3]; kread(fil,c,3);
        pal[i]=int32_t((uint32_t(c[0])<<18)+(uint32_t(c[1])<<10)+(uint32_t(c[2])<<2)+(i<<24));
    }
}

#include "kvx-gl-oracle.inc"
#include "kvx_gl_client.inc"

struct Snapshot
{
    std::array<int32_t,4> dims;
    std::array<float,3> pivot;
    std::vector<std::array<int32_t,2>> ranges;
    std::vector<std::array<int32_t,4>> colors;
    bool operator==(Snapshot const &o) const
    {
        return dims==o.dims && pivot==o.pivot && ranges==o.ranges && colors==o.colors;
    }
};
static Snapshot snapshot()
{
    return {{voxsiz.x,voxsiz.y,voxsiz.z,vcolhashsizm1},
        {voxpiv.x,voxpiv.y,voxpiv.z},ranges,colors};
}
static void reset()
{
    DO_FREE_AND_NULL(vbit); DO_FREE_AND_NULL(vcolhashead); DO_FREE_AND_NULL(vcol);
    assert(!openCount && !liveAlloc);
    voxsiz={}; voxpiv={}; yzsiz=0; vcolhashsizm1=0; vnum=vmax=0;
    ranges.clear(); colors.clear();
}
int main()
{
    std::mt19937 rng(0xef1966);
    unsigned checks=0;
    for(unsigned i=0;i<192;++i)
    {
        auto m=makeMip(2+int32_t(rng()%8),3+int32_t(rng()%9),11+int32_t(rng()%26),rng);
        Bytes file;
        appendMip(file,m);
        if(i%2) appendMip(file,makeMip(3,4,10,rng));
        appendPalette(file);
        if(i%3==0)
            for(size_t p=file.size()-768;p<file.size();++p) file[p]=uint8_t(rng()%64);
        auto const original=file;
        source=&file;
        assert(loadKVXVFSLegacy("asset.kvx")==0);
        auto const expected=snapshot();
        reset();
        assert(loadKVXNBMemoryLegacy(reinterpret_cast<char const *>(file.data()),int32_t(file.size()))==0);
        assert(snapshot()==expected && file==original);
        reset();
        assert(loadkvx("asset.kvx")==0 && snapshot()==expected && file==original);
        reset();
        assert(loadKVXMemoryForGL(file.data(),int32_t(file.size()))==0 && snapshot()==expected && file==original);
        reset();
        ++checks;
    }
    auto m=makeMip(3,5,10,rng);
    Bytes file; appendMip(file,m); appendPalette(file); source=&file;
    shortRead=true;
    assert(loadkvx("asset.kvx")==-1 && !liveAlloc && !openCount && ranges.empty() && colors.empty());
    shortRead=false; missing=true;
    assert(loadkvx("asset.kvx")==-1 && !liveAlloc && !openCount);
    missing=false;
    assert(loadKVXMemoryForGL(nullptr,1280)==-1 && !liveAlloc);
    for(size_t p=4;p<file.size();++p)
    {
        assert(loadKVXMemoryForGL(file.data(),int32_t(p))==-1);
        assert(!liveAlloc && !openCount && ranges.empty() && colors.empty());
    }
    std::printf("PASS %u original Duke/SW VFS and pinned NBlood buffer parity cases; short reads/provider failure and malformed prefixes\n",checks);
}
