#include "compat.h"
#include "kplib.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <chrono>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#define ASMNAME(x)
#ifdef KPLIB_BASELINE
#include "baseline_png.inc"
#else
#include "candidate_png.inc"
#endif
#include "metadata_oracle.inc"
namespace loguru { [[noreturn]] void log_and_abort(int,const char*,const char*,unsigned,const char*,...) { std::abort(); } }

template<typename T> static void record(FILE *output, const T &value)
{
    assert(std::fwrite(&value, sizeof(value), 1, output)==1);
}

static void metadataRecord(FILE *output, const std::vector<char> &file, int seed)
{
    if (B_UNBUF32(file.data())!=B_LITTLE32(0x474e5089u) || B_UNBUF32(file.data()+4)!=B_LITTLE32(0x0a1a0a0du)) return;
    filptr=(const uint8_t *)file.data()+8;
    int32_t length=-1;
    paleng=0;bakcol=0;bakr=seed+3;bakg=seed+7;bakb=seed+9;
    xsiz=ysiz=seed+10;intlac=-1;xsizbpl=-2;kcoltype=0;bitdepth=8;
    for(int i=0;i<256;++i) palcol[i]=seed*4093+i*37;
    for(int i=0;i<4;++i) xmn[i]=seed*5+i;
#if defined(KPLIB_BASELINE) || defined(KPLIB_PREVIOUS_METADATA)
    int rc=legacyReadMetadata(length); int setup=rc<0 ? -2 : legacyPresetMetadata();
#else
    int rc=readPngMetadata(length); int setup=rc<0 ? -2 : presetPngMetadata();
#endif
    record(output,rc);record(output,setup);record(output,length);
    record(output,intptr_t(filptr-(const uint8_t*)file.data()));
    record(output,xsiz);record(output,ysiz);record(output,intlac);record(output,kcoltype);record(output,bitdepth);
    record(output,paleng);record(output,bakcol);record(output,bakr);record(output,bakg);record(output,bakb);
    record(output,trnsrgb);record(output,filter1st);record(output,filterest);record(output,palcol);
    record(output,xmn);record(output,xsizbpl);
}

static void pngRecord(FILE *output, const std::vector<char> &file, int width, int height, int length, int seed)
{
    paleng=0; bakcol=0; numhufblocks=zlibcompflags=0; filtype=-1;
    for (int i=0;i<256;++i) palcol[i]=seed*4093+i*37;
    kcoltype=int8_t(seed);bitdepth=int8_t(seed+1);
    const uint32_t guard=0xdeadbeef;
    int stride=(width+3)*4;
    std::vector<uint32_t> pixels(8+(width+3)*height+8,guard);
    int rc=kpngrend(file.data(),length,(intptr_t)&pixels[8],stride,width,height);
    for (int i=0;i<8;++i) assert(pixels[i]==guard && pixels[pixels.size()-1-i]==guard);
    for (int y=0;y<height;++y)
        for (int x=width;x<width+3;++x)
            assert(pixels[8+y*(width+3)+x]==guard);
    record(output,rc);record(output,paleng);record(output,bakcol);record(output,bakr);record(output,bakg);record(output,bakb);record(output,numhufblocks);record(output,zlibcompflags);
    record(output,filtype);record(output,kcoltype);record(output,bitdepth);record(output,palcol);
    record(output,filter1st);record(output,filterest);record(output,ixoff);record(output,iyoff);
    record(output,ixstp);record(output,iystp);record(output,ixsiz);record(output,intlac);record(output,xsizbpl);
    record(output,nbpl);record(output,xplc);record(output,yplc);record(output,xr0);record(output,xr1);
    record(output,xm);record(output,filt);record(output,trnsrgb);record(output,opixbuf0);record(output,opixbuf1);
    record(output,hxbit);record(output,abstab10);record(output,ibuf0);record(output,ibuf1);record(output,nbuf0);record(output,nbuf1);
    record(output,qhufval0);record(output,qhufval1);record(output,qhufbit0);record(output,qhufbit1);
    record(output,clen);record(output,cclen);record(output,bitpos);record(output,nbitpos);
    // All synthetic scanlines are at most 1028 bytes; the larger buffer is
    // intentionally sampled beyond the visible row to detect stray writes.
    assert(std::fwrite(olinbuf,1,4096,output)==4096);
    assert(std::fwrite(slidebuf,1,32768,output)==32768);
    assert(std::fwrite(pixels.data(),sizeof(uint32_t),pixels.size(),output)==pixels.size());
}
static void zipRecord(FILE *output, int fixture, int mode)
{
    std::string base="zip-"+std::to_string(fixture)+"-"+std::to_string(mode==3 ? 0 : mode);
    std::ifstream expected(base+".expected",std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(expected)),{});
    FILE *file=std::fopen((base+(mode==3 ? ".expected" : ".bin")).c_str(),"rb"); assert(file && !bytes.empty());
    std::fseek(file,0,SEEK_END); int compressed=std::ftell(file); std::rewind(file);
    kzfs={}; kzfs.fil=file; kzfs.comptyp=mode==3 ? 0 : 8; kzfs.compleng=compressed; kzfs.leng=int(bytes.size());
    if (!pnginited) { pnginited=1; initpngtables(); }
    gslidew=0x7fffffff;
    auto read=[&](int length) {
        int pos=kzfs.pos, want=std::min(length,kzfs.leng-pos);
        std::vector<char> dst(size_t(length)+16, char(0x57));
        int n=kzread(dst.data()+8,length); assert(n==want);
        assert(std::equal(dst.begin()+8,dst.begin()+8+n,bytes.begin()+pos));
        for(int i=0;i<8;++i) assert(dst[i]==char(0x57) && dst[size_t(length)+8+i]==char(0x57));
        record(output,n);record(output,kzfs.pos);record(output,kzfs.comptell);record(output,kzfs.jmpplc);
        record(output,gslidew);record(output,gslider);record(output,bitpos);
        record(output,clen);record(output,cclen);record(output,ibuf0);record(output,ibuf1);
        record(output,nbuf0);record(output,nbuf1);record(output,qhufval0);record(output,qhufval1);
        record(output,qhufbit0);record(output,qhufbit1);
    };
    for(int length: {1,3,8191,8192,16383,5,32769,75000}) read(length);
    kzseek(3,SEEK_SET);read(33); // restart from before the retained 32 KiB window
    kzseek(32760,SEEK_SET);read(19);read(60000);
    kzseek(-9,SEEK_END);read(21);read(1);read(0);
    std::fclose(file);kzfs.fil=nullptr;
}

static void huffRecord(FILE *output, const std::vector<int32_t> &lengths, int quickBits)
{
    auto saved=lengths;
    std::array<int32_t,290> tab; tab.fill(-229017);
    std::array<int32_t,34> maxbit; maxbit.fill(-229017);
    std::array<int32_t,514> qval; qval.fill(-229017);
    std::array<uint8_t,514> qbit; qbit.fill(0x77);
    hufgencode(lengths.data(),int32_t(lengths.size()),tab.data()+1,maxbit.data()+1);
    qhufgencode(tab.data()+1,maxbit.data()+1,qval.data()+1,qbit.data()+1,quickBits);
    assert(lengths==saved);
    assert(tab.front()==-229017 && tab.back()==-229017 && maxbit.front()==-229017 && maxbit.back()==-229017);
    assert(qval.front()==-229017&&qbit.front()==0x77);
    for(size_t i=(size_t(1)<<quickBits)+1;i<qval.size();++i) assert(qval[i]==-229017&&qbit[i]==0x77);
    record(output,tab);record(output,maxbit);record(output,qval);record(output,qbit);
}
static void huffmanCases(FILE *output)
{
    std::vector<int32_t> fixed(288,8);
    std::fill(fixed.begin()+144,fixed.begin()+256,9);
    std::fill(fixed.begin()+256,fixed.begin()+280,7);
    huffRecord(output,fixed,9); huffRecord(output,std::vector<int32_t>(32,5),6);
    huffRecord(output,std::vector<int32_t>(288,0),9);
    std::vector<int32_t> single(32,0);single[12]=1;huffRecord(output,single,6);
    std::mt19937 rand(302);
    for(int i=0;i<188;++i)
    {
        std::vector<int32_t> d{1,1};
        int n=2+rand()%180;
        while(int(d.size())<n)
        {
            size_t j=rand()%d.size(); if(d[j]>=15)continue;
            ++d[j];d.push_back(d[j]);
        }
        d.resize(288,0);
        std::shuffle(d.begin(),d.end(),rand);
        huffRecord(output,d,(i%2)?9:6);
    }
}

#ifndef KPLIB_BASELINE
// Interleave two distinct owner contexts using the actual core entrypoints;
// compare to running the exact same chunks consecutively on fresh contexts.
struct Rows
{
    int width,height,ctype,components;
    std::vector<uint32_t> out;
    intptr_t frame;
    int32_t stride,ox,oy,xs,ys,inter=0,xoff=0,yoff=0,xstep=0,ystep=0,ix=0,pitch=0,row=0;
    int8_t col,depth=8;
    uint8_t line[256]{},p0[4]{},p1[4]{};
    int32_t x=0,y=0,m=0,filter=-1,r0=0,r1=0;
    intptr_t nf=0;
    int32_t next[4]{};
    int32_t first=-1,est=0,trns=0,palette[256]{},abs[1024]{},huff[59][2]{};
    AndroidKpPngState state;
    Rows(int w,int h,int c,int channels):
     width(w),height(h),ctype(c),components(channels),out((w+3)*h,0xdeadbeef),
     frame((intptr_t)out.data()),stride((w+3)*4),ox(w),oy(h),xs(w),ys(h),col(int8_t(c)),
     state{frame,stride,ox,oy,xs,ys,inter,xoff,yoff,xstep,ystep,ix,pitch,row,
          col,depth,line,p0,p1,x,y,m,filter,r0,r1,nf,next,first,est,trns,palette,abs}
    {
        for(int i=0;i<components;++i)next[i]=(i+1)%components;
        for(int i=0;i<256;++i)palette[i]=int32_t(0xff000000u + i*0x10101u);
        AndroidKpPngInitTables(huff,abs);AndroidKpPngInitPass(&state);
    }
    std::vector<uint8_t> encoded(int seed) const
    {
        std::vector<uint8_t> v;
        for(int r=0;r<height;++r){v.push_back(uint8_t(r%5));for(int c=0;c<width*components;++c)v.push_back(uint8_t(seed+r*43+c*19));}
        return v;
    }
    void feed(const std::vector<uint8_t>& v,size_t offset,size_t length)
    {
        AndroidKpPngPutBuffer(&state,v.data()+offset,int32_t(length));
    }
    bool same(const Rows &b) const
    {
        return out==b.out&&std::memcmp(line,b.line,sizeof(line))==0&&
            std::memcmp(p0,b.p0,sizeof(p0))==0&&std::memcmp(p1,b.p1,sizeof(p1))==0&&
            x==b.x&&y==b.y&&m==b.m&&filter==b.filter&&first==b.first&&est==b.est;
    }
};
struct MetadataOwner
{
    const uint8_t *cursor;
    int32_t length=-1,xs=0,ys=0,it=-1,pc=0,bg=0,r=3,g=7,b=9,tr=0,first=-1,est=0,pitch=-2;
    int8_t depth=8,ctype=0;
    std::array<int32_t,256> pal{};
    std::array<int32_t,4> channels{};
    int rc=-99, setup=-99;
    AndroidKpPngMetadataState state;
    MetadataOwner(const std::vector<char> &file,int seed):cursor((const uint8_t*)file.data()+8),
        state{cursor,length,xs,ys,it,pc,bg,r,g,b,tr,first,est,depth,ctype,pal.data()}
    {for(int i=0;i<256;++i)pal[i]=seed*4093+i*37;for(int i=0;i<4;++i)channels[i]=seed*5+i;}
    void parse(){rc=AndroidKpPngReadMetadata(&state,tabledivide32,unexpectedPngTransparency);}
    void preset(){setup=rc<0 ? -2 : AndroidKpPngPreset(ctype,depth,xs,channels.data(),pal.data(),&pitch,131072);}
    bool same(const MetadataOwner &x) const {
        return cursor==x.cursor&&length==x.length&&xs==x.xs&&ys==x.ys&&it==x.it&&pc==x.pc&&bg==x.bg&&r==x.r&&g==x.g&&b==x.b&&tr==x.tr&&first==x.first&&est==x.est&&pitch==x.pitch&&depth==x.depth&&ctype==x.ctype&&pal==x.pal&&channels==x.channels&&rc==x.rc&&setup==x.setup;
    }
};
static void independentMetadata()
{
    auto load=[](const char *name){std::ifstream f(name,std::ios::binary);return std::vector<char>((std::istreambuf_iterator<char>(f)),{});};
    auto av=load("meta-0.png"),bv=load("meta-9.png");
    MetadataOwner a(av,1),b(bv,19),aa(av,1),bb(bv,19);
    a.parse();b.parse();a.preset();b.preset();aa.parse();aa.preset();bb.parse();bb.preset();
    assert(a.same(aa)&&b.same(bb));std::puts("PASS two independent PNG metadata owner contexts");
}
static void independentRows()
{
    Rows a(11,13,6,4),b(7,9,0,1),aa(11,13,6,4),bb(7,9,0,1);
    auto av=a.encoded(9),bv=b.encoded(23);
    for(size_t i=0;i<av.size()||i<bv.size();++i)
    {
        if(i<av.size()) a.feed(av,i,1);
        if(i<bv.size()) b.feed(bv,i,1);
    }
    for(size_t i=0;i<av.size();++i)aa.feed(av,i,1);
    for(size_t i=0;i<bv.size();++i)bb.feed(bv,i,1);
    assert(a.same(aa)&&b.same(bb));
    std::puts("PASS two independent PNG owner contexts, interleaved one-byte chunks");
}
#endif
int main(int argc,char **argv)
{
    assert(argc==2);
    initdivtables();
    if(std::string(argv[1])=="--png-bench") {
        struct Image { std::vector<char> bytes; int w,h,len; };
        std::vector<Image> images; std::ifstream manifest("manifest.txt");std::string filename;int w,h,len;
        while(manifest>>filename>>w>>h>>len) {std::ifstream f(filename,std::ios::binary);images.push_back({std::vector<char>((std::istreambuf_iterator<char>(f)),{}),w,h,len});}
        for(int round=0;round<7;++round) {
            int64_t nanos=0;
            for(auto &im:images) {
                std::vector<uint32_t> pixels((im.w+3)*im.h,0);
                paleng=0;bakcol=0;numhufblocks=zlibcompflags=0;filtype=-1;
                auto start=std::chrono::steady_clock::now();
                kpngrend(im.bytes.data(),im.len,(intptr_t)pixels.data(),(im.w+3)*4,im.w,im.h);
                nanos+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
            }
            if(round) std::printf("PNG_BENCH_NS %lld\n",(long long)nanos);
        }
        return 0;
    }
    FILE *out=std::fopen(argv[1],"wb");assert(out);
    huffmanCases(out);
    std::ifstream manifest("manifest.txt");
    std::string name;int width,height,length,count=0;
    while(manifest>>name>>width>>height>>length)
    {
        std::ifstream f(name,std::ios::binary);assert(f);
        std::vector<char> data((std::istreambuf_iterator<char>(f)),{});
        metadataRecord(out,data,count);
        pngRecord(out,data,width,height,length,count++);
        if (count<=12) zipRecord(out,(count-1)/4,(count-1)%4);
    }
    std::ifstream meta("meta-only.txt");int metadataCases=0;
    while(meta>>name){std::ifstream f(name,std::ios::binary);std::vector<char> data((std::istreambuf_iterator<char>(f)),{});metadataRecord(out,data,metadataCases++);}
    assert(metadataCases==12);
    std::puts("PNG metadata cursor/state and exact pitch boundary fixtures: 12");
    std::fclose(out);
    std::printf("PNG/ZIP parity fixture: %d images, 12 ZIP members and 192 Huffman codebooks\n",count);
#ifndef KPLIB_BASELINE
    independentRows();
    independentMetadata();
#endif
}
