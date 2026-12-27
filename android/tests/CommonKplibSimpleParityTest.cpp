#include "compat.h"
#include "android_kplib_simple.h"
#include <cstdio>
#include <vector>
#include <array>
#include <cassert>
#include <intrin.h>
static int32_t palcol[256], paleng;
static int8_t kcoltype, bitdepth;
static uint8_t suffix[4100], filbuffer[768], tempstack[4096];
static int32_t prefix[4100];
#define klrotl(i, sh) _lrotl(i, sh)
#ifdef KPLIB_BASELINE
#include "baseline_simple.inc"
#include "baseline_gif.inc"
#else
#include "android_kplib_simple_client.inc"
#include "android_kplib_gif_client.inc"
#endif
namespace loguru { [[noreturn]] void log_and_abort(int,const char*,const char*,unsigned,const char*,...) { std::abort(); } }
using Bytes=std::vector<uint8_t>;
static void put(Bytes& b, size_t i, uint32_t v, int len){for(int j=0;j<len;j++)b.at(i+j)=uint8_t(v>>(8*j));}
static Bytes tga(bool rle,bool top,bool reverse,int depth){
    int w=5,h=3;Bytes b(18+128,0);b[2]=rle?10:2;b[12]=w;b[14]=h;b[16]=depth;b[17]=(top?32:0)|(reverse?16:0);
    size_t at=18; if(rle) b[at++]=uint8_t(w*h-1);
    for(int n=0;n<w*h;n++)for(int k=0;k<depth/8;k++)b[at++]=uint8_t(n*13+k*41);
    b.resize(at+8);return b;
}
static Bytes bmp(bool top,int depth){
    int w=5,h=3, row=((w*depth+31)>>5)*4, colors=depth<16?(1<<depth):0, offset=54+colors*4;
    Bytes b(offset+row*h+8,0); b[0]='B';b[1]='M';put(b,10,offset,4);put(b,14,40,4);put(b,18,w,4);put(b,22,top?-h:h,4);
    put(b,26,1,2);put(b,28,depth,2);
    for(int i=0;i<colors;i++)for(int k=0;k<3;k++)b[54+i*4+k]=uint8_t(i*7+k*31);
    for(int i=0;i<row*h;i++)b[offset+i]=uint8_t(i*13+29);return b;
}
static Bytes pcx(int planes,bool rle){
    int w=5,h=3,row=6;Bytes b(128,0);b[0]=10;b[1]=5;b[2]=1;b[3]=8;put(b,8,w-1,2);put(b,10,h-1,2);b[65]=planes;put(b,66,row,2);
    for(int y=0;y<h;y++)for(int p=0;p<planes;p++)for(int x=0;x<row;x++){
        uint8_t val=uint8_t(y*13+p*23+x*7);
        if(rle)b.push_back(0xc1); b.push_back(val);
    }
    if(planes==1){ b.push_back(12); for(int n=0;n<768;n++)b.push_back(uint8_t(n*7));}
    return b;
}
static Bytes gif(bool local,bool alpha,bool interlace,bool offsets,bool split,bool grow){
    int w=5,h=8;Bytes b(13,0);
    b[0]='G';b[1]='I';b[2]='F';b[3]='8';b[4]='9';b[5]='a';put(b,6,w+(offsets?1:0),2);put(b,8,h+(offsets?1:0),2);
    b[10]=local?0:0x80;
    if(!local)for(uint8_t c:{0,20,40,100,200,255})b.push_back(c);
    if(alpha) for(uint8_t c:{0x21,0xf9,4,1,0,0,0,0})b.push_back(c);
    b.push_back(0x2c);size_t at=b.size();b.resize(at+9,0);put(b,at,offsets?1:0,2);put(b,at+2,offsets?1:0,2);put(b,at+4,w,2);put(b,at+6,h,2);
    b[at+8]=(local?128:0)|(interlace?64:0);
    if(local)for(uint8_t c:{0,20,40,100,200,255})b.push_back(c);
    b.push_back(2);
    Bytes packed;unsigned accum=0,bits=0,width=3,next=6;bool first=true;
    auto emit=[&](unsigned code){accum|=code<<bits;bits+=width;while(bits>=8){packed.push_back(uint8_t(accum));accum>>=8;bits-=8;}};
    emit(4);
    for(int n=0;n<w*h;n++){
        if(!grow&&n){emit(4);width=3;next=6;first=true;}
        emit((n*3+n/5)&1);
        if(first)first=false;else {next++;if(next==(1u<<width)&&width<12)width++;}
    }
    emit(5);if(bits)packed.push_back(uint8_t(accum));
    // The original decoder prefetches beyond the last needed code. Trailing data
    // after EOI is ignored by standard decoders; preserve the old padded read.
    packed.resize(packed.size()+8,0);
    for(size_t i=0;i<packed.size();){size_t n=std::min(packed.size()-i,split?size_t(5):size_t(255));b.push_back(uint8_t(n));b.insert(b.end(),packed.begin()+i,packed.begin()+i+n);i+=n;}
    b.push_back(0);b.push_back(0x3b);b.resize(b.size()+8,0);return b;
}
static void record(FILE *f, int kind, const Bytes& b,int w,int h,int seed) {
    for(int i=0;i<256;i++)palcol[i]=seed*4099+i*31;
    paleng=seed;kcoltype=int8_t(seed+2);bitdepth=int8_t(seed+4);
    int stride=(w+3)*4;
    std::vector<uint32_t> pixels(4+(w+3)*h+4,0xdeadbeef);
    auto out=(intptr_t)&pixels[4];int rc;
    if(kind==0)rc=ktgarend((const char*)b.data(),int(b.size()),out,stride,w,h);
    else if(kind==1)rc=kbmprend((const char*)b.data(),int(b.size()),out,stride,w,h);
    else if(kind==2)rc=kpcxrend((const char*)b.data(),int(b.size()),out,stride,w,h);
    else rc=kgifrend((const char*)b.data(),int(b.size()),out,stride,w,h);
    for(int i=0;i<4;i++)assert(pixels[i]==0xdeadbeef&&pixels[pixels.size()-1-i]==0xdeadbeef);
    for(int y=0;y<h;y++)for(int x=w;x<w+3;x++)assert(pixels[4+y*(w+3)+x]==0xdeadbeef);
    fwrite(&rc,4,1,f);fwrite(pixels.data(),4,pixels.size(),f);fwrite(palcol,4,256,f);fwrite(&paleng,4,1,f);fwrite(&kcoltype,1,1,f);fwrite(&bitdepth,1,1,f);
    if(kind==3){fwrite(prefix,4,4100,f);fwrite(suffix,1,4100,f);fwrite(filbuffer,1,768,f);fwrite(tempstack,1,4096,f);}
}
int main(int argc,char**argv){
    assert(argc==2);FILE*f=fopen(argv[1],"wb");assert(f);int n=0;
    for(int w:{3,5,7})for(int h:{2,3,5}) {
        for(bool a:{false,true})for(bool b:{false,true})for(bool c:{false,true})for(int d:{16,24,32})record(f,0,tga(a,b,c,d),w,h,n++);
        for(bool a:{false,true})for(int d:{1,4,8,16,24,32})record(f,1,bmp(a,d),w,h,n++);
        for(int p:{1,3})for(bool r:{false,true})record(f,2,pcx(p,r),w,h,n++);
        for(bool loc:{false,true})for(bool alpha:{false,true})for(bool il:{false,true})for(bool off:{false,true})for(bool split:{false,true})for(bool grow:{false,true})record(f,3,gif(loc,alpha,il,off,split,grow),w,h,n++);
        auto badg=gif(false,false,false,false,false,false);badg[0]=0;record(f,3,badg,w,h,n++);
        auto badt=tga(false,false,false,24);badt[2]=0;record(f,0,badt,w,h,n++);
        auto badb=bmp(false,24);badb[26]=0;record(f,1,badb,w,h,n++);
        auto badp=pcx(1,false);badp[0]=0;record(f,2,badp,w,h,n++);
    }
    fclose(f);printf("%d cases\n",n);
}
