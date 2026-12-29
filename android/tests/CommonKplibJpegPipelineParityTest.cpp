#include "compat.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>
namespace loguru { [[noreturn]] void log_and_abort(int,const char*,const char*,unsigned,const char*,...) { std::abort(); } }
static intptr_t kp_frameplace;
static int32_t kp_bytesperline,kp_xres,kp_yres;
static int8_t kcoltype,bitdepth;
static int allocCalls,freeCalls,liveAllocs;
static void *trackedAlloc(size_t n){++allocCalls;++liveAllocs;auto *p=std::malloc(n);assert(p);return p;}
static void trackedFree(void *p){if(p){++freeCalls;--liveAllocs;std::free(p);}}
#undef Xmalloc
#undef Xfree
#define Xmalloc(n) trackedAlloc(n)
#define Xfree(p) trackedFree(p)
#ifdef KPLIB_BASELINE
#include "baseline_jpeg_pipeline.inc"
#else
#include "candidate_jpeg_pipeline.inc"
#endif

template<typename T> static void record(FILE *f,const T &v){assert(std::fwrite(&v,sizeof(v),1,f)==1);}
static std::vector<int32_t> calls;
static void tracedRender(int32_t x,int32_t y,int32_t *dc)
{
    calls.push_back(x);calls.push_back(y);
    yrbrend(x,y,dc);
}
static void recordImage(FILE *f,const std::vector<char>& bytes,int w,int h,int length,int seed,int expected)
{
    const uint32_t guard=0xdeadbeef;
    std::vector<uint32_t> pixels(8+(w+3)*h+8,guard);
    calls.clear();allocCalls=freeCalls=liveAllocs=0;
    kcoltype=int8_t(seed);bitdepth=int8_t(seed+1);
    kplib_yrbrend_func=tracedRender;
    auto rc=kpegrend(bytes.data(),length,(intptr_t)&pixels[8],(w+3)*4,w,h);
    assert(kplib_yrbrend_func==tracedRender);
    kplib_yrbrend_func=yrbrend;
    assert(liveAllocs==0);
    if(expected>=0 && (rc!=0 || int(calls.size())!=expected*2))
    { std::fprintf(stderr,"JPEG case %d: expected %d MCU calls, got %zu rc=%d\n",seed,expected,calls.size()/2,rc); std::abort(); }
    for(int i=0;i<8;++i)assert(pixels[i]==guard&&pixels[pixels.size()-1-i]==guard);
    for(int y=0;y<h;++y)for(int x=w;x<w+3;++x)assert(pixels[8+y*(w+3)+x]==guard);
    record(f,rc);record(f,kcoltype);record(f,bitdepth);record(f,allocCalls);record(f,freeCalls);
    int n=int(calls.size());record(f,n);if(n)assert(std::fwrite(calls.data(),4,n,f)==size_t(n));
    record(f,gnumcomponents);record(f,lnumcomponents);record(f,gcompid);record(f,gcomphsamp);record(f,gcompvsamp);
    record(f,gcompquantab);record(f,gcomphsampshift);record(f,gcompvsampshift);record(f,lcompid);
    record(f,lcompdc);record(f,lcompac);record(f,lcomphsamp);record(f,lcompvsamp);record(f,lcompquantab);
    record(f,lcomphvsamp0);record(f,lcomphsampshift0);record(f,lcompvsampshift0);record(f,clipxdim);record(f,clipydim);
    record(f,hufmaxatbit);record(f,hufvalatbit);record(f,hufcnt);record(f,hufnumatbit);record(f,huftable);
    record(f,hufquickval);record(f,hufquickbits);record(f,hufquickcnt);record(f,quantab);record(f,dct);record(f,lastdc);
    record(f,unzig);record(f,zigit);record(f,dcflagor);record(f,colclip);record(f,colclipup8);record(f,colclipup16);record(f,crmul);record(f,cbmul);
    assert(std::fwrite(pixels.data(),sizeof(uint32_t),pixels.size(),f)==pixels.size());
    // Exhaust a representative set of Huffman prefixes after marker parsing.
    for(int table=0;table<8;++table)if(hufcnt[table]){
        for(int curbits:{16,19,24,31}) for(int i=0;i<64;++i){
            int val=0,bits=0;huffgetval(table,curbits,int((uint32_t(i)*2654435761u)^(uint32_t(seed)*31337u)),&val,&bits);
            record(f,val);record(f,bits);
        }
    }
}
static void rasterCases(FILE *f)
{
    initkpeg();
    const uint32_t guard=0xdeadbeef;
    std::mt19937 random(303);
    for(int n=0;n<192;++n){
        lnumcomponents=n%5?3:1;
        // A grayscale MCU uses the two neutral chroma blocks at dct[10]
        // and dct[11]. Its sampling must be 1x1, as in valid SOF/SOS.
        lcomphsampshift0=lnumcomponents==1 ? 0 : n%3;
        lcompvsampshift0=lnumcomponents==1 ? 0 : (n/3)%2;
        const int hs=1<<lcomphsampshift0,vs=1<<lcompvsampshift0,w=1+int(random()%49),h=1+int(random()%35);
        lcomphsamp[0]=hs;lcompvsamp[0]=vs;lcomphvsamp0=hs*vs;
        std::array<int32_t,12*64> block{};
        for(int i=0;i<640;++i)block[i]=(int(random()%127)-63)*1048576;
        auto copied=block;
        std::vector<uint32_t> image(8+(w+3)*h+8,guard);
        kp_frameplace=(intptr_t)&image[8];kp_bytesperline=(w+3)*4;clipxdim=w;clipydim=h;
        int x=int(random()%32),y=int(random()%26);
        if(n%7==0)x=-1;if(n%11==0)y=-1;
        yrbrend(x,y,block.data());
        assert(block==copied);
        for(int i=0;i<8;++i)assert(image[i]==guard&&image[image.size()-1-i]==guard);
        for(int r=0;r<h;++r)for(int c=w;c<w+3;++c)assert(image[8+r*(w+3)+c]==guard);
        assert(std::fwrite(image.data(),4,image.size(),f)==image.size());
    }
}
int main(int argc,char **argv)
{
    assert(argc==2);
    FILE *out=std::fopen(argv[1],"wb");assert(out);
    std::ifstream manifest("manifest.txt");
    std::string name;int w,h,length,expected,count=0;
    while(manifest>>name>>w>>h>>length>>expected){
        std::ifstream in(name,std::ios::binary);assert(in);
        std::vector<char> data((std::istreambuf_iterator<char>(in)),{});
        std::printf("%d %s %ld ",count,name.c_str(),std::ftell(out));
        recordImage(out,data,w,h,length,count++,expected);
        std::printf("%ld\n",std::ftell(out));
    }
    rasterCases(out);
    std::fclose(out);
    std::printf("JPEG fixture: %d images and 192 direct raster cases\n",count);
}
