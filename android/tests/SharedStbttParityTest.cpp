#include "imgui.h"
#include "core_stbtt.h"
#include "imstb_truetype.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#include <algorithm>
#include <array>
#include <vector>
#include <fstream>
#include <iterator>
#include <thread>
extern "C" {
int BaselineFont_GetFontOffsetForIndex(const unsigned char*,int);
int BaselineFont_InitFont(stbtt_fontinfo*,const unsigned char*,int);
int BaselineFont_FindGlyphIndex(const stbtt_fontinfo*,int);
float BaselineFont_ScaleForPixelHeight(const stbtt_fontinfo*,float);
void BaselineFont_GetFontVMetrics(const stbtt_fontinfo*,int*,int*,int*);
void BaselineFont_GetGlyphHMetrics(const stbtt_fontinfo*,int,int*,int*);
void BaselineFont_GetGlyphBitmapBox(const stbtt_fontinfo*,int,float,float,int*,int*,int*,int*);
void BaselineFont_GetGlyphBitmapBoxSubpixel(const stbtt_fontinfo*,int,float,float,float,float,int*,int*,int*,int*);
void BaselineFont_MakeGlyphBitmapSubpixelPrefilter(const stbtt_fontinfo*,unsigned char*,int,int,int,float,float,float,float,int,int,float*,float*,int);
}
using Bytes=std::vector<unsigned char>;
struct Heap {size_t allocations=0,frees=0,live=0,bytes=0; bool fail=false; bool operator==(const Heap&b)const{return allocations==b.allocations&&frees==b.frees&&live==b.live&&bytes==b.bytes;}};
static thread_local Heap client,alternate;
struct alignas(std::max_align_t) Header {Heap*owner;unsigned magic;};
static void *heap_alloc(Heap&h,size_t n){++h.allocations;h.bytes+=n;if(h.fail)return nullptr;auto*p=static_cast<Header*>(malloc(sizeof(Header)+n));assert(p);p->owner=&h;p->magic=0xc01def; ++h.live; return p+1;}
static void heap_free(Heap&h,void*q){++h.frees;if(!q)return;auto*p=static_cast<Header*>(q)-1;assert(p->owner==&h&&p->magic==0xc01def&&h.live);--h.live;free(p);}
namespace ImGui {void* MemAlloc(size_t n){return heap_alloc(client,n);}void MemFree(void*p){heap_free(client,p);}}
static void *other_alloc(size_t n){return heap_alloc(alternate,n);}
static void other_free(void*p){heap_free(alternate,p);}
static const EdukeFontAllocator other{other_alloc,other_free};
struct Glyph {std::array<int,4> box;std::array<int,2> metrics;Bytes raster;float subx,suby;Heap heap;bool operator==(const Glyph&g)const{return box==g.box&&metrics==g.metrics&&raster==g.raster&&!memcmp(&subx,&g.subx,sizeof(float))&&!memcmp(&suby,&g.suby,sizeof(float))&&heap==g.heap;}};
static Glyph render(int mode,const stbtt_fontinfo&f,int glyph,float sx,float sy,float shiftx,float shifty,int ox,int oy,bool fail=false){
    Glyph g{};client={};alternate={};client.fail=alternate.fail=fail;
    auto box=mode==0?BaselineFont_GetGlyphBitmapBoxSubpixel:mode==1?stbtt_GetGlyphBitmapBoxSubpixel:EdukeFont_GetGlyphBitmapBoxSubpixel;
    auto metrics=mode==0?BaselineFont_GetGlyphHMetrics:mode==1?stbtt_GetGlyphHMetrics:EdukeFont_GetGlyphHMetrics;
    box(&f,glyph,sx,sy,shiftx,shifty,&g.box[0],&g.box[1],&g.box[2],&g.box[3]);metrics(&f,glyph,&g.metrics[0],&g.metrics[1]);
    int w=g.box[2]-g.box[0]+ox-1,h=g.box[3]-g.box[1]+oy-1;assert(w>0&&h>0&&w<512&&h<512);
    int stride=w+7;g.raster.assign(32+stride*h+32,0xa5);unsigned char*dst=g.raster.data()+32;
    for(int row=0;row<h;++row)memset(dst+row*stride,0,w);
    stbtt_fontinfo before;memcpy(&before,&f,sizeof f);
    if(mode==0)BaselineFont_MakeGlyphBitmapSubpixelPrefilter(&f,dst,w,h,stride,sx,sy,shiftx,shifty,ox,oy,&g.subx,&g.suby,glyph);
    else if(mode==1)stbtt_MakeGlyphBitmapSubpixelPrefilter(&f,dst,w,h,stride,sx,sy,shiftx,shifty,ox,oy,&g.subx,&g.suby,glyph);
    else EdukeFont_MakeGlyphBitmapSubpixelPrefilter(&f,dst,w,h,stride,sx,sy,shiftx,shifty,ox,oy,&g.subx,&g.suby,glyph,&other);
    assert(!memcmp(&before,&f,sizeof f)&&client.live==0&&alternate.live==0);
    assert(mode==2?client.allocations==0:alternate.allocations==0);
    g.heap=mode==2?alternate:client;
    for(int row=0;row<h;++row)for(int x=w;x<stride;++x)assert(dst[row*stride+x]==0xa5);
    assert(std::all_of(g.raster.begin(),g.raster.begin()+32,[](unsigned char v){return v==0xa5;}));
    assert(std::all_of(g.raster.end()-32,g.raster.end(),[](unsigned char v){return v==0xa5;}));
    if(!fail){bool nonzero=false;for(int row=0;row<h;++row)for(int x=0;x<w;++x)nonzero|=dst[row*stride+x]!=0;assert(nonzero&&g.heap.allocations);}
    return g;
}
static size_t parity(const Bytes&data,bool failures){
    assert(BaselineFont_GetFontOffsetForIndex(data.data(),0)==0&&stbtt_GetFontOffsetForIndex(data.data(),0)==0&&EdukeFont_GetFontOffsetForIndex(data.data(),0)==0);
    assert(BaselineFont_GetFontOffsetForIndex(data.data(),1)==-1&&stbtt_GetFontOffsetForIndex(data.data(),1)==-1);
    stbtt_fontinfo f{},g{},k{};int sentinel=123;
    f.userdata=g.userdata=k.userdata=&sentinel;
    assert(BaselineFont_InitFont(&f,data.data(),0)&&stbtt_InitFont(&g,data.data(),0)&&EdukeFont_InitFont(&k,data.data(),0));
    assert(!memcmp(&f,&g,sizeof f)&&!memcmp(&f,&k,sizeof f)&&f.userdata==&sentinel);
    std::array<int,3>a{},b{},c{};BaselineFont_GetFontVMetrics(&f,&a[0],&a[1],&a[2]);stbtt_GetFontVMetrics(&g,&b[0],&b[1],&b[2]);EdukeFont_GetFontVMetrics(&k,&c[0],&c[1],&c[2]);assert(a==b&&a==c);
    size_t count=0;
    for(int cp:{0,32,65,66,67,68,0x2665,0x1f600}){
        int glyph=BaselineFont_FindGlyphIndex(&f,cp);assert(stbtt_FindGlyphIndex(&g,cp)==glyph&&EdukeFont_FindGlyphIndex(&k,cp)==glyph);if(cp>=65&&cp<=67)assert(glyph==cp-64);else assert(glyph==0);
        if(!glyph)continue;
        for(float pixels:{11.0f,23.5f,46.0f}) {
            float scale=BaselineFont_ScaleForPixelHeight(&f,pixels),s2=stbtt_ScaleForPixelHeight(&g,pixels),s3=EdukeFont_ScaleForPixelHeight(&k,pixels);
            assert(!memcmp(&scale,&s2,sizeof scale)&&!memcmp(&scale,&s3,sizeof scale));
            std::array<int,4>x{},y{},z{};BaselineFont_GetGlyphBitmapBox(&f,glyph,scale,scale,&x[0],&x[1],&x[2],&x[3]);stbtt_GetGlyphBitmapBox(&g,glyph,scale,scale,&y[0],&y[1],&y[2],&y[3]);EdukeFont_GetGlyphBitmapBox(&k,glyph,scale,scale,&z[0],&z[1],&z[2],&z[3]);assert(x==y&&x==z);
            for(int ox:{1,2,3})for(int oy:{1,2})for(float shift:{0.0f,0.25f}){
                auto u=render(0,f,glyph,scale*ox,scale*oy,shift,shift/2,ox,oy);
                auto v=render(1,g,glyph,scale*ox,scale*oy,shift,shift/2,ox,oy);
                auto w=render(2,k,glyph,scale*ox,scale*oy,shift,shift/2,ox,oy);
                assert(u==v&&u==w);++count;
            }
        }
    }
    if(failures){auto u=render(0,f,1,0.04f,0.04f,0,0,1,1,true);auto v=render(1,g,1,0.04f,0.04f,0,0,1,1,true);auto w=render(2,k,1,0.04f,0.04f,0,0,1,1,true);assert(u==v&&u==w);}
    return count;
}
static Bytes read(const char*path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>());}
int main(int argc,char**argv){
    assert(argc==3);auto ttf=read(argv[1]);auto otf=read(argv[2]);
    size_t t=parity(ttf,true),o=parity(otf,false);
    std::array<std::thread,4> threads;for(size_t i=0;i<threads.size();++i)threads[i]=std::thread([&,i]{assert(parity(i%2?ttf:otf,false)==108);});
    for(auto&t:threads)t.join();
    printf("PASS %zu TTF + %zu CFF/OTF raster cases: glyph lookup/metrics, byte-identical masks and offsets, strided guard bytes, original client allocation/failure and direct alternate owner routing, immutable fontinfo and 4 concurrent threads\n",t,o);
}
