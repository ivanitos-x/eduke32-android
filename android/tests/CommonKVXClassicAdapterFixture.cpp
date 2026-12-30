#define main rawDecoderFixtureMain
#include "CommonKVXDecoderParityTest.cpp"
#undef main
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <cctype>

#define B_BIG_ENDIAN 0
#define B_LITTLE16(x) (x)
#define B_LITTLE32(x) (x)
#define Bmemcpy std::memcpy
#define Bmemset std::memset
#define LOG_F(...) ((void)0)
#define DLOG_IF_F(...) ((void)0)
#define bitmap_size(x) ((x)/8)
#define USE_OPENGL 1
static constexpr int MAXVOXMIPS=5, MAXVOXELS=8, kMaxVoxels=8, PALETTE_MAIN=1, CACHE1D_PERMANENT=255;
static int paletteloaded=PALETTE_MAIN, g_haveVoxels=0;
static uint8_t voxpal[768], palette[768], PaletteIndexFullbright[32], maxvoxcol;
static intptr_t voxoff[MAXVOXELS][MAXVOXMIPS]{};
static char voxlock[MAXVOXELS][MAXVOXMIPS]{};
static size_t lengths[MAXVOXELS][MAXVOXMIPS]{};
static void *voxmodels[MAXVOXELS]{};
static char *voxfilenames[MAXVOXELS]{};

struct rgb24_t {uint8_t r,g,b;};
static void bitmap_clear(uint8_t *b,int i){b[i>>3] &= ~(1u<<(i&7));}
static int bitmap_test(uint8_t const *b,int i){return b[i>>3] & (1u<<(i&7));}
static uint8_t paletteGetClosestColorWithBlacklist(uint8_t r,uint8_t g,uint8_t b,uint8_t max,uint8_t const *mask)
{
    // Deterministic mock of the existing palette matcher; these parameters and
    // callers are the original production remap functions in both comparisons.
    int candidate=(int(r)+2*int(g)+3*int(b))%(int(max)+1);
    for(int i=0;i<=max;++i){ if(!bitmap_test(mask,candidate)) return uint8_t(candidate); candidate=(candidate+1)%(int(max)+1); }
    return 0;
}

static Bytes const *source=nullptr;
static size_t cursor=0;
static int openCount=0,liveAlloc=0;
static bool shortRead=false;
static void *Xmalloc(size_t n){auto p=std::malloc(n?n:1); assert(p); ++liveAlloc; return p;}
static void Xfree(void *p){if(p){--liveAlloc;std::free(p);}}
static char * Xstrdup(char const *s){size_t n=std::strlen(s)+1; auto p=static_cast<char *>(Xmalloc(n)); std::memcpy(p,s,n); return p;}
static void voxfree(void *p){Xfree(p);}
struct Cache
{
    void allocateBlock(intptr_t *handle,int32_t length,char *)
    {
        for(int x=0;x<MAXVOXELS;++x) for(int i=0;i<MAXVOXMIPS;++i)
            if(handle==&voxoff[x][i]) {assert(!*handle); *handle=reinterpret_cast<intptr_t>(Xmalloc(length)); lengths[x][i]=size_t(length); return;}
        assert(false);
    }
} g_cache;
using buildvfs_kfd=int;
static constexpr int buildvfs_kfd_invalid=-1;
static int kopen4load(char const *,int){assert(!openCount && source);++openCount;cursor=0;return 1;}
static int32_t kfilelength(int){return int32_t(source->size());}
static int32_t klseek(int,int32_t offset,int whence){int32_t base=whence==SEEK_CUR?int32_t(cursor):whence==SEEK_END?int32_t(source->size()):0; assert(base+offset>=0 && size_t(base+offset)<=source->size()); cursor=size_t(base+offset);return int32_t(cursor);}
static int32_t kread(int,void *dst,size_t n){assert(openCount==1);n=std::min(n,source->size()-cursor);if(shortRead&&n)--n;std::memcpy(dst,source->data()+cursor,n);cursor+=n;return int32_t(n);}
static void kclose(int){assert(openCount==1);--openCount;}

struct DICTNODE { int lockCount; size_t size; };
struct Resource
{
    DICTNODE node{};
    bool missing=false;
    DICTNODE *Lookup(int32_t,char const *) { return missing?nullptr:&node; }
    void *Lock(DICTNODE *h) {++h->lockCount;return const_cast<uint8_t *>(source->data());}
    void Unlock(DICTNODE *h) {assert(h->lockCount>0);--h->lockCount;}
} gSysRes;

#include "kvx-classic-oracle.inc"
#include "kvx_classic_client.inc"
#include "kvx_nblood_classic_client.inc"

static void reset(bool cacheOwned=true)
{
    for(int x=0;x<MAXVOXELS;++x)
    {
        for(int i=0;i<MAXVOXMIPS;++i){if(cacheOwned)Xfree(reinterpret_cast<void *>(voxoff[x][i]));voxoff[x][i]=0;lengths[x][i]=0;voxlock[x][i]=0;}
        voxfree(voxmodels[x]);voxmodels[x]=nullptr;Xfree(voxfilenames[x]);voxfilenames[x]=nullptr;
    }
    assert(!openCount && !liveAlloc);
    std::memset(voxpal,0xa7,sizeof(voxpal));maxvoxcol=0;g_haveVoxels=0;
    gSysRes.node={0,source?source->size():0};
}
struct State
{
    Bytes pal;std::array<Bytes,5> mips;uint8_t maxColor;int have;
    bool operator==(State const &o) const{return pal==o.pal&&mips==o.mips&&maxColor==o.maxColor&&have==o.have;}
};
static State snapshot()
{
    State s{Bytes(voxpal,voxpal+768),{},maxvoxcol,g_haveVoxels};
    for(int i=0;i<MAXVOXMIPS;++i)if(voxoff[0][i])
    {auto p=reinterpret_cast<uint8_t const *>(voxoff[0][i]);s.mips[i]=Bytes(p,p+lengths[0][i]);}
    assert(voxfilenames[0]&&std::strcmp(voxfilenames[0],"test.kvx")==0);
    return s;
}
static void verifyClassic(Bytes const &file)
{
    auto original=file;source=&file;reset();
    assert(qloadkvxLegacy(0,"test.kvx")==0);
    auto const expected=snapshot();reset();
    assert(qloadkvx(0,"test.kvx")==0 && snapshot()==expected && file==original);
    reset();
}
static std::array<intptr_t,5> nbOffsets()
{
    std::array<intptr_t,5> a{};
    for(int i=0;i<MAXVOXMIPS;++i)if(voxoff[0][i])a[i]=voxoff[0][i]-reinterpret_cast<intptr_t>(source->data());
    return a;
}
int main(int argc,char **argv)
{
    std::mt19937 rng(0xaa1117);
    for(size_t i=0;i<768;++i)palette[i]=uint8_t(rng());
    for(size_t i=0;i<32;++i)PaletteIndexFullbright[i]=uint8_t(rng());
    unsigned classicCases=0,nbCases=0,realCases=0;
    for(unsigned i=0;i<128;++i)
    {
        Bytes file;
        appendMip(file,makeMip(5+int32_t(rng()%4),6+int32_t(rng()%5),20,rng));
        appendMip(file,makeMip(5,6,20,rng));
        if(i%2)appendMip(file,makeMip(1,1,1,rng)); // legacy-small tail
        appendPalette(file);
        verifyClassic(file);++classicCases;
        Bytes nbFile;
        appendMip(nbFile,makeMip(6,7,20,rng));
        for(int j=1;j<5;++j)appendMip(nbFile,makeMip(1,1,1+rng()%2,rng));
        appendPalette(nbFile);
        source=&nbFile;reset(false);qloadvoxelLegacy(0);
        assert(gSysRes.node.lockCount==1);auto expected=nbOffsets();auto original=nbFile;
        reset(false);qloadvoxel(0);assert(nbOffsets()==expected && nbFile==original && gSysRes.node.lockCount==1);
        reset(false);++nbCases;
    }
    // Read-only local corpus. Only paths supplied explicitly by caller.
    for(int i=1;i<argc;++i)
      for(auto const &ent:std::filesystem::recursive_directory_iterator(argv[i]))
      {
        if(!ent.is_regular_file())continue;
        auto ext=ent.path().extension().string();
        std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return char(std::tolower(c));});
        if(ext!=".kvx")continue;
        std::ifstream f(ent.path(),std::ios::binary);f.seekg(0,std::ios::end);auto n=f.tellg();f.seekg(0);
        if(n<=0||n>32*1024*1024)continue;
        Bytes file(size_t(n),0);f.read(reinterpret_cast<char *>(file.data()),n);assert(f);
        KVXMipView mips[5];KVXFileView view{};
        assert(EDukeKVXDecodeFile(file.data(),file.size(),KVXColumnMode::ClassicOffsets,mips,5,&view));
        verifyClassic(file);++realCases;
      }
    Bytes malformed;appendMip(malformed,Bytes{1,2,3});appendPalette(malformed);source=&malformed;reset(false);
    assert(qloadkvx(0,"test.kvx")==-1 && !liveAlloc && !openCount);
    qloadvoxel(0);assert(gSysRes.node.lockCount==0&&nbOffsets()==(std::array<intptr_t,5>{}));
    Bytes valid;appendMip(valid,makeMip(3,4,5,rng));appendPalette(valid);source=&valid;reset(false);
    shortRead=true;assert(qloadkvx(0,"test.kvx")==-1&&!liveAlloc&&!openCount);shortRead=false;
    qloadvoxel(0);assert(gSysRes.node.lockCount==1&&voxoff[0][0]&&!voxoff[0][1]);reset(false);
    std::printf("PASS %u exact Duke/SW Classic remap synthetic cases, %u pinned NBlood RFF 5-mip pointer/lock cases, %u real local KVX Classic corpus cases; malformed/short reads/fallback\n",classicCases,nbCases,realCases);
}
