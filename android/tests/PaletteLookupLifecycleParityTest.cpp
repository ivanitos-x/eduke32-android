#include "android_palette_lookup.h"
#include <array>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <algorithm>

struct Fixture {
    std::vector<uint8_t> input;
    size_t cursor=0, failCall=0, failBytes=0, calls=0;
    int reservedStart=248;
    std::vector<uint32_t> trace;
    std::array<std::array<char,2048>,256> storage{};
    std::array<char*,256> tables{};
    bool mutate=false;
};
static Fixture *active=nullptr;
static bool read(void *opaque,void *out,int32_t bytes)
{
    auto &f=*static_cast<Fixture*>(opaque); ++f.calls;
    size_t amount=std::min(size_t(bytes),f.input.size()-f.cursor);
    if(f.calls==f.failCall) amount=std::min(amount,f.failBytes);
    f.trace.insert(f.trace.end(),{1u,uint32_t(f.cursor),uint32_t(bytes),uint32_t(amount)});
    if(amount) std::memcpy(out,f.input.data()+f.cursor,amount);
    f.cursor+=amount;return amount!=size_t(bytes);
}
static void reserved(int32_t pal){active->trace.insert(active->trace.end(),{2u,uint32_t(pal)});}
static void make(int32_t pal,const char *remap,uint8_t r,uint8_t g,uint8_t b,char nofloor)
{
    auto &f=*active;f.trace.insert(f.trace.end(),{3u,uint32_t(pal),uint32_t(r),uint32_t(g),uint32_t(b),uint32_t(nofloor),uint32_t(remap!=nullptr)});
    if(remap)for(int i=0;i<256;++i)f.trace.push_back(uint8_t(remap[i]));
    f.tables[pal]=f.tables[0];
    if(f.mutate && pal<255 && pal%7==0)f.tables[pal+1]=f.tables[0];
}
static void release(int32_t pal)
{
    auto &f=*active; f.trace.insert(f.trace.end(),{4u,uint32_t(pal)});
    f.tables[pal]=nullptr;
    if(f.mutate && pal<255 && pal%5==0)f.tables[pal+1]=nullptr;
}
static int oldLoad(Fixture &f)
{
    uint8_t numlookups;char remapbuf[256];
    if(read(&f,&numlookups,1))return -1;
    for(int j=0;j<numlookups;++j){uint8_t palnum;if(read(&f,&palnum,1))return -1;
        if(palnum>=f.reservedStart){reserved(palnum);return -2;}
        if(read(&f,remapbuf,256))return -1;make(palnum,remapbuf,0,0,0,0);}
    return 0;
}
static void oldFog(char *const*palookup)
{
    for(int j=1;j<=255-3;++j)if(!palookup[j]&&!palookup[j+1]&&!palookup[j+2]&&!palookup[j+3]){
        make(j,nullptr,60,60,60,1);make(j+1,nullptr,60,0,0,1);make(j+2,nullptr,0,60,0,1);make(j+3,nullptr,0,0,60,1);break;}
}
static void oldNormalize(char *const*palookup,int count,int shades)
{
    for(int j=1;j<count;++j){if(palookup[j]&&palookup[j]!=palookup[0]&&!memcmp(palookup[0],palookup[j],256*shades))release(j);
        if(!palookup[j])make(j,nullptr,0,0,0,1);}
}
static uint32_t seed=0x4318ed29;
static uint32_t rnd(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
static void init(Fixture &f,int pattern)
{
    for(int j=0;j<256;++j){f.storage[j].fill(j%3==0?0:char(j));f.tables[j]=j==0?f.storage[0].data():pattern==0?nullptr: f.storage[j].data();}
}
static void same(const Fixture &a,const Fixture &b)
{
    assert(a.cursor==b.cursor && a.calls==b.calls && a.trace==b.trace && a.storage==b.storage);
    for(int j=0;j<256;++j){auto find=[](const Fixture &f,int j){if(!f.tables[j])return -1;for(int i=0;i<256;++i)if(f.tables[j]==f.storage[i].data())return i;return -2;};assert(find(a,j)==find(b,j));}
}
int main()
{
    int checks=0;uint64_t digest=0;
    // Every byte truncation for 0/1/2/4 rows, duplicates included. Every reserved boundary.
    for(int n:{0,1,2,4})for(int cut=0;cut<=1+257*n;++cut)for(int mode=0;mode<2;++mode)
    {
        Fixture a,b;init(a,0);init(b,0);a.input.push_back(uint8_t(n));
        for(int i=0;i<n;++i){a.input.push_back(uint8_t(i%2? 17: mode?248:17));for(int q=0;q<256;++q)a.input.push_back(uint8_t(q+i));}
        a.input.resize(cut);b.input=a.input;active=&a;int x=oldLoad(a);active=&b;int y=AndroidPaletteLoadLookups(&b,b.reservedStart,read,reserved,make);assert(x==y);same(a,b);digest=digest*131+uint32_t(x)+a.trace.size();++checks;
    }
    // Inject short reads at all call sites and vary every possible palette index.
    for(int pal=0;pal<256;++pal)for(int fail=0;fail<6;++fail)
    {
        Fixture a,b;init(a,0);init(b,0);a.input.push_back(2);a.input.push_back(uint8_t(pal));for(int q=0;q<256;++q)a.input.push_back(uint8_t(rnd()));a.input.push_back(uint8_t(pal));for(int q=0;q<256;++q)a.input.push_back(uint8_t(rnd()));
        a.failCall=b.failCall=fail;a.failBytes=b.failBytes=fail%2?0:127;b.input=a.input;active=&a;int x=oldLoad(a);active=&b;int y=AndroidPaletteLoadLookups(&b,b.reservedStart,read,reserved,make);assert(x==y);same(a,b);++checks;
    }
    // The maximum byte-count: repeated valid palettes, exact EOF, last-row truncation and reserved last row.
    for(int mode=0;mode<3;++mode){Fixture a,b;init(a,0);init(b,0);a.input.push_back(255);for(int row=0;row<255;++row){a.input.push_back(uint8_t(mode==2 && row==254?248:row%248));for(int q=0;q<256;++q)a.input.push_back(uint8_t(row+q));}if(mode==1)a.input.pop_back();b.input=a.input;active=&a;int x=oldLoad(a);active=&b;int y=AndroidPaletteLoadLookups(&b,b.reservedStart,read,reserved,make);assert(x==y);same(a,b);++checks;}
    // First legal fog gap at every index, including no-gap. Then randomized alias/free/make state.
    for(int gap=0;gap<=252;++gap){Fixture a,b;init(a,1);init(b,1);if(gap)for(int j=gap;j<gap+4;++j)a.tables[j]=b.tables[j]=nullptr;active=&a;oldFog(a.tables.data());active=&b;AndroidPaletteSetupDefaultFog(b.tables.data(),make);same(a,b);++checks;}
    for(int trial=0;trial<384;++trial){Fixture a,b;init(a,1);init(b,1);a.mutate=b.mutate=trial%3==0;for(int j=1;j<256;++j){int v=rnd()%4;if(v==0)a.tables[j]=b.tables[j]=nullptr;else if(v==1){a.tables[j]=a.tables[0];b.tables[j]=b.tables[0];}else if(v==2){a.tables[j]=a.storage[j/2].data();b.tables[j]=b.storage[j/2].data();}}int shades=trial%9;active=&a;oldNormalize(a.tables.data(),256,shades);active=&b;AndroidPaletteNormalizeLookups(b.tables.data(),256,shades,release,make);same(a,b);digest=digest*131+a.trace.size();++checks;}
    std::printf("Palette lookup loader/fog/alias trace parity: %d complete cases, digest %016llx\n",checks,(unsigned long long)digest);
}
