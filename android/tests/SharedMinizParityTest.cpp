
// The fixture only needs the exact public miniz types, not the engine's
// unrelated C++ small-allocator implementation. The codec C objects below
// still compile the real compatibility header and allocation macros.
#define compat_h_
#include "miniz.h"
#include "core_miniz_allocator.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

extern "C" {
#define EDUKE_MINIZ_RESULT(ret, name, params, args) ret baseline_##name params;
#define EDUKE_MINIZ_VOID(ret, name, params, args) ret baseline_##name params;
#define EDUKE_MINIZ_STREAM_INIT EDUKE_MINIZ_RESULT
#include "core_miniz_api.inc"
#undef EDUKE_MINIZ_STREAM_INIT
#undef EDUKE_MINIZ_RESULT
#undef EDUKE_MINIZ_VOID
}
using Buffer=std::vector<unsigned char>;
static Buffer data(size_t n,bool repeats) {
    Buffer b(n);uint32_t x=0x1249acfe;
    for(size_t i=0;i<n;++i){x=x*1664525u+1013904223u;b[i]=repeats?static_cast<unsigned char>((i/71+i%7)%19):static_cast<unsigned char>(x>>24);}
    return b;
}
struct Counters { size_t allocations=0,frees=0,bytes=0;bool fail=false; };
static void *allocate(void *p,size_t n,size_t s) {auto &c=*static_cast<Counters*>(p);++c.allocations;c.bytes+=n*s;return c.fail?nullptr:std::calloc(n,s);}
static void release(void*p,void*q) {auto &c=*static_cast<Counters*>(p);++c.frees;std::free(q);}
static bool eq(Counters a,Counters b) {return a.allocations==b.allocations&&a.frees==b.frees&&a.bytes==b.bytes;}
struct Sink {Buffer bytes;size_t calls=0;bool fail=false;};
static mz_bool out_cb(const void *p,int len,void *user) {auto &s=*static_cast<Sink*>(user);++s.calls;if(s.fail)return MZ_FALSE;auto*v=static_cast<const unsigned char*>(p);s.bytes.insert(s.bytes.end(),v,v+len);return MZ_TRUE;}
static int in_cb(const void*p,int len,void*user){return out_cb(p,len,user);}
static Buffer stream(bool reference,const Buffer&src,Counters &cnt,int bits) {
    auto init=reference?baseline_mz_deflateInit2:mz_deflateInit2;
    auto call=reference?baseline_mz_deflate:mz_deflate;
    auto end=reference?baseline_mz_deflateEnd:mz_deflateEnd;
    mz_stream st{};st.zalloc=allocate;st.zfree=release;st.opaque=&cnt;
    assert(init(&st,6,MZ_DEFLATED,bits,8,MZ_DEFAULT_STRATEGY)==MZ_OK);
    assert(st.zalloc==allocate&&st.zfree==release&&st.opaque==&cnt);
    st.next_in=src.data();st.avail_in=static_cast<unsigned>(src.size());
    Buffer result;
    for(int i=0;;++i){
        assert(i<100000);unsigned char dst[113];st.next_out=dst;st.avail_out=sizeof(dst);
        int code=call(&st,MZ_FINISH);
        result.insert(result.end(),dst,dst+sizeof(dst)-st.avail_out);
        if(code==MZ_STREAM_END)break;
        assert(code==MZ_OK||code==MZ_BUF_ERROR);
    }
    assert(st.total_in==src.size()&&st.total_out==result.size());
    assert(end(&st)==MZ_OK);return result;
}
static Buffer unstream(bool reference,const Buffer&src,Counters &cnt,int bits) {
    auto init=reference?baseline_mz_inflateInit2:mz_inflateInit2;
    auto call=reference?baseline_mz_inflate:mz_inflate;
    auto end=reference?baseline_mz_inflateEnd:mz_inflateEnd;
    mz_stream st{};st.zalloc=allocate;st.zfree=release;st.opaque=&cnt;
    assert(init(&st,bits)==MZ_OK);
    assert(st.zalloc==allocate&&st.zfree==release&&st.opaque==&cnt);
    st.next_in=src.data();st.avail_in=static_cast<unsigned>(src.size());
    Buffer result;
    for(int i=0;;++i){
        assert(i<100000);unsigned char dst[173];st.next_out=dst;st.avail_out=sizeof(dst);
        int code=call(&st,MZ_NO_FLUSH);
        result.insert(result.end(),dst,dst+sizeof(dst)-st.avail_out);
        if(code==MZ_STREAM_END)break;
        assert(code==MZ_OK||code==MZ_BUF_ERROR);
    }
    assert(st.total_in==src.size()&&st.total_out==result.size());assert(end(&st)==MZ_OK);return result;
}
static void parity(const Buffer &src,int level) {
    static unsigned char empty=0;
    const unsigned char* p=src.empty()?&empty:src.data();
    auto lim=mz_compressBound(static_cast<mz_ulong>(src.size()));
    assert(lim==baseline_mz_compressBound(static_cast<mz_ulong>(src.size())));
    Buffer a(lim,0xa5),b(lim,0xa5);mz_ulong al=lim,bl=lim;
    int ea=baseline_mz_compress2(a.data(),&al,p,static_cast<mz_ulong>(src.size()),level);
    int eb=mz_compress2(b.data(),&bl,p,static_cast<mz_ulong>(src.size()),level);
    assert(ea==eb&&ea==MZ_OK&&al==bl&&a==b);
    for(int mode=0;mode<3;++mode) {
        Buffer in(a.begin(),a.begin()+al);
        if(mode==1&&in.size()>2)in.resize(in.size()-2);
        if(mode==2&&!in.empty())in[in.size()/2]^=0x31;
        Buffer oa(src.size()+32,0x52),ob=oa;
        mz_ulong x=oa.size(),y=ob.size(),il=in.size(),jl=il;
        int xrc=baseline_mz_uncompress2(oa.data(),&x,in.data(),&il);
        int yrc=mz_uncompress2(ob.data(),&y,in.data(),&jl);
        assert(xrc==yrc&&x==y&&il==jl&&oa==ob);
        if(mode==0){assert(xrc==MZ_OK&&x==src.size());assert(std::equal(src.begin(),src.end(),oa.begin()));}
    }
    assert(mz_adler32(1,p,src.size())==baseline_mz_adler32(1,p,src.size()));
    assert(mz_crc32(0,p,src.size())==baseline_mz_crc32(0,p,src.size()));
    size_t h1=0,h2=0;
    void *heap1=baseline_tdefl_compress_mem_to_heap(p,src.size(),&h1,TDEFL_WRITE_ZLIB_HEADER|128);
    void *heap2=tdefl_compress_mem_to_heap(p,src.size(),&h2,TDEFL_WRITE_ZLIB_HEADER|128);
    assert(heap1&&heap2&&h1==h2&&!std::memcmp(heap1,heap2,h1));
    Buffer raw(src.size()+1);
    assert(tinfl_decompress_mem_to_mem(raw.data(),raw.size(),heap2,h2,TINFL_FLAG_PARSE_ZLIB_HEADER)==src.size());
    baseline_mz_free(heap1);mz_free(heap2);
}
extern "C" void miniz_test_heap_owner(int);
extern "C" void *eduke_core_miniz_def_alloc_func(void *,size_t,size_t);
extern "C" void eduke_core_miniz_def_free_func(void *,void *);
static size_t alternate_allocs=0,alternate_frees=0;
static void *alternate_alloc(size_t n,int,const char*,const char*){++alternate_allocs;return std::malloc(n);}
static void *alternate_realloc(void *p,size_t n,int,const char*,const char*){return std::realloc(p,n);}
static void alternate_free(void *p){++alternate_frees;std::free(p);}
int main(){
    miniz_test_heap_owner(1);
    // Verify the public callbacks installed on the default stream still
    // point to the exact client-local symbols, usable outside a core scope.
    mz_stream ds{};assert(mz_deflateInit(&ds,6)==MZ_OK);
    assert(ds.zalloc==miniz_def_alloc_func&&ds.zfree==miniz_def_free_func);
    void *q=ds.zalloc(ds.opaque,1,77);assert(q);ds.zfree(ds.opaque,q);
    assert(mz_deflateEnd(&ds)==MZ_OK);
    // Enter a different allocator, call another client's wrapper inside,
    // then use outer core default allocation again. Verify scope restoration.
    EdukeMinizAllocator alt{alternate_alloc,alternate_realloc,alternate_free};
    const EdukeMinizAllocator *prior=eduke_core_miniz_push(&alt);
    void *a=eduke_core_miniz_def_alloc_func(nullptr,1,12);
    void *local=miniz_def_alloc_func(nullptr,1,12);miniz_def_free_func(nullptr,local);
    eduke_core_miniz_def_free_func(nullptr,a);
    assert(alternate_allocs==1&&alternate_frees==1);
    eduke_core_miniz_pop(prior);

    for(size_t n: {size_t(0),size_t(1),size_t(31),size_t(257),size_t(4096),size_t(65553)})
        for(bool repeats:{false,true})for(int level:{0,1,6,9,10})parity(data(n,repeats),level);
    Buffer b=data(19051,true);
    for(int bits:{-15,15}){
        Counters c1{},c2{};auto a=stream(true,b,c1,bits);auto z=stream(false,b,c2,bits);assert(a==z&&eq(c1,c2)&&c1.allocations&&c1.allocations==c1.frees);
        Counters d1{},d2{};assert(unstream(true,a,d1,bits)==b&&unstream(false,z,d2,bits)==b&&eq(d1,d2)&&d1.allocations==d1.frees);
    }
    Counters fail1{},fail2{};fail1.fail=fail2.fail=true;
    mz_stream x{},y{};x.zalloc=y.zalloc=allocate;x.zfree=y.zfree=release;x.opaque=&fail1;y.opaque=&fail2;
    assert(baseline_mz_deflateInit(&x,6)==mz_deflateInit(&y,6)&&eq(fail1,fail2));
    for(bool fail:{false,true}) {
        Sink s1{},s2{};s1.fail=s2.fail=fail;
        auto ret1=baseline_tdefl_compress_mem_to_output(b.data(),b.size(),out_cb,&s1,TDEFL_WRITE_ZLIB_HEADER|128);
        auto ret2=tdefl_compress_mem_to_output(b.data(),b.size(),out_cb,&s2,TDEFL_WRITE_ZLIB_HEADER|128);
        assert(ret1==ret2&&s1.bytes==s2.bytes&&s1.calls==s2.calls);
        if(!fail){Sink i1{},i2{};size_t n1=s1.bytes.size(),n2=s2.bytes.size();assert(baseline_tinfl_decompress_mem_to_callback(s1.bytes.data(),&n1,in_cb,&i1,TINFL_FLAG_PARSE_ZLIB_HEADER)==tinfl_decompress_mem_to_callback(s2.bytes.data(),&n2,in_cb,&i2,TINFL_FLAG_PARSE_ZLIB_HEADER));assert(i1.bytes==b&&i2.bytes==b&&n1==n2&&i1.calls==i2.calls);}
    }
    for(int channels=1;channels<=4;++channels)for(int level:{0,6,9})for(bool flip:{false,true}){
        Buffer img=data(37*13*channels,false);size_t a=0,z=0;
        void *p=baseline_tdefl_write_image_to_png_file_in_memory_ex(img.data(),37,13,channels,&a,level,flip);
        void *q=tdefl_write_image_to_png_file_in_memory_ex(img.data(),37,13,channels,&z,level,flip);
        assert(p&&q&&a==z&&std::memcmp(p,q,a)==0);
        baseline_mz_free(p);mz_free(q);
    }
    assert(!std::strcmp(baseline_mz_version(),mz_version()));
    for(int code=-10;code<=3;++code){auto p=baseline_mz_error(code);auto q=mz_error(code);assert((!p&&!q)||(p&&q&&!std::strcmp(p,q)));}
    std::array<std::thread,4> threads;
    for(size_t i=0;i<threads.size();++i)threads[i]=std::thread([i]{miniz_test_heap_owner(static_cast<int>(i)+2);parity(data(10201+i*113,i%2!=0),6);});
    for(auto &t:threads)t.join();
    puts("PASS shared miniz exact 60 payload/level cases, corrupt/truncated input, stream raw/zlib + custom alloc/failed allocation, callback ownership, 24 PNG parity cases, errors/CRC/Adler and 4 concurrent streams");
}
