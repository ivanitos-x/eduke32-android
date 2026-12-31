#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>
#include <tuple>
#include <utility>
#include <array>
#define USE_GLEXT 1
#define MAXPALOOKUPS 256
#define BMAX_PATH 256
#define Bstrlen(s) int32_t(std::strlen(s))
#define Bstrcasecmp _stricmp
#define DO_FREE_AND_NULL(p) do { Xfree(p); (p)=nullptr; } while (0)
struct VecI { int32_t x,y,z; };
struct VecF { float x,y,z; };
struct voxmodel_t {
    int32_t mdnum, is8bit; float scale,bscale; VecI siz; VecF piv;
    void *mytex,*vertex,*index; uint32_t *texid;
};
struct Harness {
    voxmodel_t model{};
    VecI voxsiz{12,34,56}; VecF voxpiv{1.5f,-3.25f,7.125f};
    void *shcntmal=nullptr,*vbit=nullptr,*vcol=nullptr,*vcolhashead=nullptr;
    int32_t vnum=0,vmax=0;
    voxmodel_t *gvox=nullptr;
    bool loadOkay=false, hit=false, meshOkay=false;
    unsigned frees=0;
    std::vector<std::string> events;
    static void *token(unsigned n) { return reinterpret_cast<void*>(uintptr_t(n)); }
    void seed(int i,bool lo,bool hi,bool mesh) {
        model={17,-2,2.f,-3.f,{4,5,6},{7.f,8.f,9.f},token(0x10),token(0x20),token(0x30),reinterpret_cast<uint32_t*>(token(0x40))};
        voxsiz={7+i,31-i,91+i}; voxpiv={float(i)*.25f,-13.25f,101.f/256.f};
        shcntmal=token(1); vbit=token(2); vcol=token(3); vcolhashead=token(4); vnum=17; vmax=42;
        gvox=(!i)?nullptr:&model; loadOkay=lo; hit=hi;meshOkay=mesh;events.clear();frees=0;
    }
    unsigned pointer(void const *p) const { return p==&model?0xabcd:unsigned(reinterpret_cast<uintptr_t>(p)); }
    void event(char const *name,unsigned v=0) { events.emplace_back(std::string(name)+":"+std::to_string(v)); }
    void Xfree(void *p) { ++frees;event("free",pointer(p)); }
    void *Xcalloc(size_t n,size_t sz) {event("calloc",unsigned(n*sz));return token(0x50);}
    void voxvbofree(voxmodel_t *p) { assert(p==&model);event("vao",pointer(p)); }
    int32_t loadvox(char const*) {event("vox");return loadOkay?0:-1;}
    int32_t loadkvx(char const*) {event("kvx");return loadOkay?0:-1;}
    int32_t loadkv6(char const*) {event("kv6");return loadOkay?0:-1;}
    int32_t loadKVXMemoryForGL(uint8_t const*,int32_t length) {event("mem",unsigned(length));return loadOkay?0:-1;}
    using buildvfs_kfd=int;
    int kopen4load(char const* f,int mode) {event("open",unsigned(std::strlen(f))+mode);return 55;}
    int32_t kfilelength(int f) {event("length",f);return 125;}
    void kclose(int f) {event("close",f);}
    void texcache_calcid(char *out,char const*f,int len,int a,int b) {event("id",len);assert(a==-1&&b==-1);std::strcpy(out,f);}
    voxmodel_t *voxcache_fetchvoxmodel(char const*f) {event("cacheGet",unsigned(std::strlen(f)));return hit?&model:nullptr;}
    voxmodel_t *vox2poly() {event("mesh");return (gvox=meshOkay?&model:nullptr);}
    void voxcache_writevoxmodel(char const*f,voxmodel_t *p) {event("cachePut",pointer(p));assert(*f);}
    struct Snapshot {
        int32_t mdnum,is8bit;float scale,bscale;VecI size;VecF piv;
        std::array<unsigned,9> pointers;int32_t n,max;unsigned frees;std::vector<std::string> events;
    };
    Snapshot snap(voxmodel_t* out) {
        return {model.mdnum,model.is8bit,model.scale,model.bscale,model.siz,model.piv,
            {pointer(model.mytex),pointer(model.vertex),pointer(model.index),pointer(model.texid),
             pointer(shcntmal),pointer(vbit),pointer(vcol),pointer(vcolhashead),pointer(gvox)*65536u+pointer(out)},
             vnum,vmax,frees,events};
    }
};
struct Old : Harness {
#include "old-lifecycle.inc"
};
struct New : Harness {
#include "new-lifecycle.inc"
};
bool eq(Harness::Snapshot const &a,Harness::Snapshot const &b) {
    return a.mdnum==b.mdnum && a.is8bit==b.is8bit && a.scale==b.scale && a.bscale==b.bscale &&
        std::memcmp(&a.size,&b.size,sizeof(VecI))==0 && std::memcmp(&a.piv,&b.piv,sizeof(VecF))==0 &&
        a.pointers==b.pointers && a.n==b.n&&a.max==b.max&&a.frees==b.frees&&a.events==b.events;
}
int main() {
    unsigned count=0;
    Old old;New fixed;
    for(int i=0;i<64;++i) for(bool read:{false,true}) for(bool hit:{false,true}) for(bool mesh:{false,true}) {
        for(auto f:{"","a","abc","four","unhandled.vxl","a.vox","a.KVX","x.kv6",".KVX"}) {
            old.seed(i,read,hit,mesh);fixed.seed(i,read,hit,mesh);
            auto a=old.voxload(f);auto b=fixed.voxload(f);
            assert(eq(old.snap(a),fixed.snap(b)));++count;
            old.voxfree(a);fixed.voxfree(b);
            assert(eq(old.snap(a),fixed.snap(b)));++count;
        }
        for(int len:{0,1,748,2147483647}) {
            old.seed(i,read,hit,mesh);fixed.seed(i,read,hit,mesh);
            auto a=old.loadkvxfrombuf("fake",len);auto b=fixed.loadkvxfrombuf("fake",len);
            assert(eq(old.snap(a),fixed.snap(b)));++count;
            old.voxfree(a);fixed.voxfree(b);
            assert(eq(old.snap(a),fixed.snap(b)));++count;
        }
    }
    std::printf("PASS %u source-real provider lifecycle/ownership traces\n", count);
}
