#include "../../source/build/include/android_kplib_zip_directory.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
using Bytes = std::vector<unsigned char>;
using Entries = std::vector<std::pair<std::string,uint32_t>>;
static void put16(Bytes& b,size_t pos,uint16_t n) { b[pos]=uint8_t(n); b[pos+1]=uint8_t(n>>8); }
static void put32(Bytes& b,size_t pos,uint32_t n) { put16(b,pos,uint16_t(n)); put16(b,pos+2,uint16_t(n>>16)); }
struct Archive { Bytes b; Entries expected; size_t cd, end; };
static Archive archive(const std::vector<std::string>& names, bool comment=false)
{
    Archive a{};
    std::vector<size_t> offsets;
    for (const auto& name:names)
    {
        auto& b=a.b; size_t p=b.size(); offsets.push_back(p);
        b.resize(p+30); put32(b,p,0x04034b50); put32(b,p+18,1); put32(b,p+22,1);
        put16(b,p+26,uint16_t(name.size())); put16(b,p+28,2);
        b.insert(b.end(),name.begin(),name.end()); b.insert(b.end(),{1,2,42});
    }
    a.cd=a.b.size();
    for (size_t i=0;i<names.size();++i)
    {
        auto& b=a.b; const auto& name=names[i]; size_t p=b.size();
        b.resize(p+46); put32(b,p,0x02014b50); put32(b,p+20,1); put32(b,p+24,1);
        put16(b,p+28,uint16_t(name.size())); put16(b,p+30,2); put16(b,p+32,3);
        put32(b,p+42,uint32_t(offsets[i]));
        b.insert(b.end(),name.begin(),name.end()); b.insert(b.end(),{3,4,5,6,7});
        if (!name.empty() && name.size()<260 && name.find('\0')==std::string::npos)
            a.expected.emplace_back(name,uint32_t(offsets[i]));
    }
    a.end=a.b.size();
    a.b.resize(a.end+22); put32(a.b,a.end,0x06054b50);
    put16(a.b,a.end+8,uint16_t(names.size())); put16(a.b,a.end+10,uint16_t(names.size()));
    put32(a.b,a.end+12,uint32_t(a.end-a.cd)); put32(a.b,a.end+16,uint32_t(a.cd));
    if (comment) { put16(a.b,a.end+20,5); a.b.insert(a.b.end(),{'c','o','m','m','!'}); }
    return a;
}
static bool scan(const Bytes& b,Entries& e,int failRead=-1,int failEmit=-1)
{
    int n=0,m=0;
    auto read=[&](uint64_t pos,void* out,size_t count) {
        if (n++==failRead || pos>b.size() || count>b.size()-pos) return false;
        std::memcpy(out,b.data()+size_t(pos),count);return true;
    };
    auto emit=[&](const char* name,uint32_t offset) {
        if (m++==failEmit) return false;
        e.emplace_back(name,offset); return true;
    };
    return AndroidKplibZipDirectory::scan<260>(b.size(),read,emit);
}
int main()
{
    unsigned cases=0;
    for (bool comment:{false,true})
    {
        for (size_t nameLength=1; nameLength<=520; ++nameLength)
        {
            auto a=archive({"maps/start.map",std::string(nameLength,'x'),"dup","dup","tiles/art"},comment);
            Entries e; assert(scan(a.b,e)&&e==a.expected); ++cases;
        }
        auto a=archive({"a",std::string(65535,'x'),std::string("a\0b",3),"last"},comment);
        Entries e;assert(scan(a.b,e)&&e==a.expected);++cases;
    }
    auto a=archive({"a","b","c"});
    for (size_t n=0;n<a.b.size()-22;++n)
    {
        Bytes b(a.b.begin(),a.b.begin()+n); Entries e;
        // Slow fallback may see a complete central prefix only after all local
        // headers; any truncation before all central bytes must fail.
        assert(!scan(b,e));++cases;
    }
    for (auto off:{a.cd+28,a.cd+30,a.cd+32})
    {
        Bytes b=a.b;put16(b,off,65535);Entries e;assert(!scan(b,e));++cases;
    }
    for (auto off:{a.cd+42,a.end+12,a.end+16})
    {
        Bytes b=a.b;put32(b,off,0xffffffffu);Entries e;assert(!scan(b,e));++cases;
    }
    for(int read=0;read<7;++read) { Entries e;assert(!scan(a.b,e,read));++cases; }
    for(int emit=0;emit<3;++emit) { Entries e;assert(!scan(a.b,e,-1,emit));++cases; }
    std::printf("PASS %u bounded ZIP directory cases\n",cases);
}
