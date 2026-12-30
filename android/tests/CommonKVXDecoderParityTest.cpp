#include "kvx_decoder.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>

using Bytes = std::vector<uint8_t>;
struct Slab
{
    int32_t x,y,z,flags;
    Bytes indices;
    bool operator==(Slab const &r) const
    { return x==r.x && y==r.y && z==r.z && flags==r.flags && indices==r.indices; }
};
using Slabs = std::vector<Slab>;

void w16(Bytes &b, size_t pos, uint16_t n)
{
    b.at(pos)=uint8_t(n); b.at(pos+1)=uint8_t(n>>8);
}
void w32(Bytes &b, size_t pos, uint32_t n)
{
    for(unsigned i=0;i<4;++i) b.at(pos+i)=uint8_t(n>>(8*i));
}
uint32_t r32(Bytes const &b, size_t pos)
{
    uint32_t n=0;
    for(unsigned i=0;i<4;++i) n |= uint32_t(b.at(pos+i))<<(8*i);
    return n;
}
uint32_t r16(Bytes const &b, size_t pos)
{
    return b.at(pos)+256u*b.at(pos+1);
}
void appendMip(Bytes &out, Bytes const &m)
{
    auto const i=out.size();
    out.resize(i+4);
    w32(out,i,uint32_t(m.size()));
    out.insert(out.end(),m.begin(),m.end());
}
void appendPalette(Bytes &out)
{
    for(unsigned i=0;i<768;++i) out.push_back(uint8_t((i*13+17)%64));
}

Bytes makeMip(int32_t xx,int32_t yy,int32_t zz,std::mt19937 &rng)
{
    size_t xy=24+4*(xx+1), data=xy+2*xx*(yy+1);
    Bytes b(data);
    w32(b,0,xx); w32(b,4,yy); w32(b,8,zz);
    w32(b,12,uint32_t(-453)); w32(b,16,923); w32(b,20,uint32_t(-1237));
    for(int32_t x=0;x<xx;++x)
    {
        auto const xbase=b.size();
        w32(b,24+4*x,uint32_t(xbase-24));
        auto const tab=xy+2*x*(yy+1);
        for(int32_t y=0;y<yy;++y)
        {
            w16(b,tab+2*y,uint16_t(b.size()-xbase));
            int32_t z=int32_t(rng()%3);
            while(z<zz && rng()%4)
            {
                auto n=std::min(1+int32_t(rng()%5),zz-z);
                b.push_back(uint8_t(z)); b.push_back(uint8_t(n)); b.push_back(uint8_t(rng()%64));
                while(n-- > 0) b.push_back(uint8_t(rng()));
                z=int32_t(b[b.size()-1] % 2)+int32_t(z)+5;
                // At most five indices per generated slab; maintain sorted z.
            }
        }
        w16(b,tab+2*yy,uint16_t(b.size()-xbase));
    }
    w32(b,24+4*xx,uint32_t(b.size()-24));
    return b;
}

// Direct independent models of the old Classic X/XY offset path and GL packed
// XY differences. Only run on known valid fixtures; decoder is tested against
// these exact streams and malformed cases separately.
Slabs legacy(Bytes const &m, KVXColumnMode mode)
{
    Slabs out;
    size_t xx=r32(m,0), yy=r32(m,4), xy=24+4*(xx+1), c=xy+2*xx*(yy+1);
    for(size_t x=0;x<xx;++x)
    {
        auto const xb=24+r32(m,24+4*x);
        for(size_t y=0;y<yy;++y)
        {
            auto a=r16(m,xy+2*(x*(yy+1)+y)), b=r16(m,xy+2*(x*(yy+1)+y+1));
            size_t start=mode==KVXColumnMode::ClassicOffsets?xb+a:c;
            size_t end=start+b-a;
            for(size_t p=start;p<end;)
            {
                auto n=m.at(p+1);
                out.push_back({int32_t(x),int32_t(y),m.at(p),m.at(p+2),
                               Bytes(m.begin()+p+3,m.begin()+p+3+n)});
                p+=3+n;
            }
            c+=b-a;
        }
    }
    return out;
}
void collect(void *o,int32_t x,int32_t y,uint8_t z,uint8_t count,uint8_t flags,uint8_t const *colors)
{
    static_cast<Slabs *>(o)->push_back({x,y,z,flags,Bytes(colors,colors+count)});
}
void checkMip(Bytes const &m,KVXColumnMode mode)
{
    auto expected=legacy(m,mode);
    Bytes unaligned{0xfa};
    unaligned.insert(unaligned.end(),m.begin(),m.end());
    auto original=unaligned;
    KVXMipView view{};
    assert(EDukeKVXDecodeMip(unaligned.data()+1,m.size(),mode,&view));
    assert(view.bytes==unaligned.data()+1 && view.length==m.size());
    assert(view.size[0]==int32_t(r32(m,0)) && view.size[1]==int32_t(r32(m,4)) && view.size[2]==int32_t(r32(m,8)));
    assert(view.pivot256[0]==-453 && view.pivot256[1]==923 && view.pivot256[2]==-1237);
    Slabs got;
    assert(EDukeKVXVisitSlabs(&view,&got,collect));
    assert(got==expected && original==unaligned);
}
void reject(Bytes const &b)
{
    for(auto mode:{KVXColumnMode::ClassicOffsets,KVXColumnMode::PackedGL})
    {
        KVXMipView view{};
        assert(!EDukeKVXDecodeMip(b.data(),b.size(),mode,&view));
        assert(view.bytes==nullptr);
    }
}
int main()
{
    std::mt19937 rng(0x3a1209);
    unsigned parity=0, truncations=0;
    for(int i=0;i<256;++i)
    {
        auto m=makeMip(2+int32_t(rng()%8),3+int32_t(rng()%9),11+int32_t(rng()%26),rng);
        for(auto mode:{KVXColumnMode::ClassicOffsets,KVXColumnMode::PackedGL})
        {
            checkMip(m,mode); ++parity;
        }
        for(size_t sz=0;sz<m.size();++sz)
        {
            Bytes shortMip(m.begin(),m.begin()+sz);
            reject(shortMip); ++truncations;
        }
    }
    // Same layout, different palette/index values in the second independent
    // mip and second file: never alias or mutate the original GL bytes.
    auto a=makeMip(4,7,20,rng);
    auto b=a;
    auto const first=24+4*(r32(a,0)+1)+2*r32(a,0)*(r32(a,4)+1);
    assert(first+3<a.size());
    b[first+3]^=0x81;
    Bytes multi;
    appendMip(multi,a); appendMip(multi,b); appendPalette(multi);
    auto immutable=multi;
    for(auto mode:{KVXColumnMode::ClassicOffsets,KVXColumnMode::PackedGL})
    {
        KVXMipView mips[4]{};
        KVXFileView file{};
        assert(EDukeKVXDecodeFile(multi.data(),multi.size(),mode,mips,4,&file));
        assert(file.count==2 && file.tail==KVXTail::End && file.palette==multi.data()+multi.size()-768);
        Slabs got0,got1;
        assert(EDukeKVXVisitSlabs(mips,&got0,collect) && EDukeKVXVisitSlabs(mips+1,&got1,collect));
        assert(got0==legacy(a,mode) && got1==legacy(b,mode) && got0!=got1);
        assert(EDukeKVXDecodeFile(multi.data(),multi.size(),mode,mips,1,&file));
        assert(file.count==1 && file.tail==KVXTail::Limit);
        assert(multi==immutable);
        // Simulate a Classic consumer copying and remapping its own mips:
        // original file, palette and second GL read must remain identical.
        auto copied=b;
        copied[first+3]^=0x44;
        assert(EDukeKVXDecodeFile(multi.data(),multi.size(),mode,mips,4,&file));
        Slabs after;
        assert(EDukeKVXVisitSlabs(mips+1,&after,collect) && after==got1);
        assert(multi==immutable);
        for(uint32_t tailSize : {1u, 0xffffffffu, 384u})
        {
            Bytes partial;
            appendMip(partial,a);
            size_t p=partial.size(); partial.resize(p+4);
            w32(partial,p,tailSize);
            if(tailSize==384u) partial.resize(partial.size()+384); // malformed dims
            appendPalette(partial);
            assert(EDukeKVXDecodeFile(partial.data(),partial.size(),mode,mips,4,&file));
            assert(file.count==1 && file.tail!=KVXTail::End && file.tail!=KVXTail::Limit);
        }
        Bytes shortTail;
        appendMip(shortTail,a); shortTail.push_back(3); appendPalette(shortTail);
        assert(EDukeKVXDecodeFile(shortTail.data(),shortTail.size(),mode,mips,4,&file) &&
               file.count==1 && file.tail==KVXTail::Truncated);
        Bytes invalid;
        appendMip(invalid,Bytes{0,1,2}); appendPalette(invalid);
        assert(!EDukeKVXDecodeFile(invalid.data(),invalid.size(),mode,mips,4,&file) && !file.palette);
    }
    // Independently corrupt dimensions, offsets, malformed slab header/count/z.
    auto invalid=a; w32(invalid,0,0); reject(invalid);
    invalid=a; w32(invalid,4,0x7fffffffu); reject(invalid);
    invalid=a; w32(invalid,8,0xffffffffu); reject(invalid);
    invalid=a; auto xy=24+4*(r32(a,0)+1);
    w16(invalid,xy,0xffffu); reject(invalid);
    invalid=a; invalid[first+1]=0; reject(invalid);
    invalid=a; invalid[first+1]=255; reject(invalid);
    invalid=a; invalid[first]=255; reject(invalid);
    invalid=a; w32(invalid,24,0xffffffffu);
    KVXMipView view{};
    assert(!EDukeKVXDecodeMip(invalid.data(),invalid.size(),KVXColumnMode::ClassicOffsets,&view));
    // Packed GL ignores X offsets as the original did.
    checkMip(invalid,KVXColumnMode::PackedGL);
    // Packed GL can use the full unsigned XY-offset field. The unchanged
    // Classic renderer consumes signed int16 offsets, so reject that unsafe
    // Classic case before exposing it to the renderer.
    constexpr int yy=128, zz=255;
    size_t const xyLarge=24+8, slabLarge=xyLarge+2*(yy+1);
    Bytes large(slabLarge);
    w32(large,0,1); w32(large,4,yy); w32(large,8,zz);
    w32(large,12,uint32_t(-453)); w32(large,16,923); w32(large,20,uint32_t(-1237));
    w32(large,24,uint32_t(slabLarge-24));
    for(int y=0;y<yy;++y)
    {
        w16(large,xyLarge+2*y,uint16_t(large.size()-slabLarge));
        large.push_back(0);large.push_back(255);large.push_back(63);
        for(int z=0;z<zz;++z)large.push_back(uint8_t(z));
    }
    w16(large,xyLarge+2*yy,uint16_t(large.size()-slabLarge));
    w32(large,28,uint32_t(large.size()-24));
    assert(!EDukeKVXDecodeMip(large.data(),large.size(),KVXColumnMode::ClassicOffsets,&view));
    checkMip(large,KVXColumnMode::PackedGL);

    std::printf("PASS KVX %u exact slab-stream checks, %u truncated mips, 2-mode multi-mip/palette/tails\n",parity,truncations);
    return 0;
}
