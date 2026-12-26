#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <map>
#include <cmath>
#include <limits>
#include <cstddef>
#include <algorithm>

static void check(bool ok, const char *what) { if (!ok) { std::fprintf(stderr, "FAIL %s\n", what); std::abort(); } }
struct Ledger {
    std::map<void*, size_t> live;
    size_t adds=0, readds=0, frees=0, peak=0;
    long failAfter=-1;
    int block=16;
};
static Ledger *active = nullptr;
static bool failAlloc(Ledger& l) { if(l.failAfter==0)return true; if(l.failAfter>0)--l.failAfter;return false; }
static void *ledgerAlloc(Ledger& l,size_t n) {
    if (failAlloc(l)) return nullptr;
    auto p=std::malloc(n ? n : 1); check(p!=nullptr,"host alloc");
    check(l.live.emplace(p,n).second,"duplicate allocation"); ++l.adds;
    l.peak=std::max(l.peak,l.live.size()); return p;
}
static void ledgerFree(Ledger& l,void *p) {
    if(!p) return;
    check(l.live.erase(p)==1,"foreign/double free");
    ++l.frees; std::free(p);
}
static void *ledgerRealloc(Ledger& l,void *p,size_t n) {
    if(!p) return ledgerAlloc(l,n);
    auto it=l.live.find(p); check(it!=l.live.end(),"foreign realloc");
    if(failAlloc(l)) return nullptr;
    auto q=std::realloc(p,n?n:1); check(q!=nullptr,"host realloc");
    l.live.erase(it); check(l.live.emplace(q,n).second,"duplicate realloc");
    ++l.readds; return q;
}
static int effectBlock=16;
#ifndef TSF_TEST_BASELINE
#define TSF_EXPLICIT_CONFIG
#include "tsf.h"
static void *explicitAlloc(void* c,size_t n){return ledgerAlloc(*static_cast<Ledger*>(c),n);}
static void *explicitRealloc(void* c,void* p,size_t n){return ledgerRealloc(*static_cast<Ledger*>(c),p,n);}
static void explicitFree(void* c,void* p){ledgerFree(*static_cast<Ledger*>(c),p);}
static tsf_config configFor(Ledger& l){return {{&l,explicitAlloc,explicitRealloc,explicitFree},&l.block};}
static tsf_config defaultConfig(){check(active!=nullptr,"default wrapper context");return configFor(*active);}
#define TSF_DEFAULT_CONFIG defaultConfig
#else
static void *testAlloc(size_t n){check(active!=nullptr,"ambient allocator");return ledgerAlloc(*active,n);}
static void *testRealloc(void* p,size_t n){check(active!=nullptr,"ambient allocator");return ledgerRealloc(*active,p,n);}
static void testFree(void* p){check(active!=nullptr,"ambient allocator");ledgerFree(*active,p);}
#define TSF_MALLOC testAlloc
#define TSF_REALLOC testRealloc
#define TSF_FREE testFree
#define TSF_RENDER_EFFECTSAMPLEBLOCK effectBlock
#endif
// For split parity compile with -DTSF_TEST_SPLIT and link core_tsf.cpp.
#ifdef TSF_TEST_SPLIT
#include "android_tsf_client.inc"
#else
#define TSF_IMPLEMENTATION
#include "tsf.h"
#endif

struct Scope { Ledger *prev; int old; Scope(Ledger &l,int b=16):prev(active),old(effectBlock){active=&l;effectBlock=b;l.block=b;} ~Scope(){active=prev;effectBlock=old;} };
struct NoAmbient {
    Ledger* prev=active;
    int old=effectBlock;
    NoAmbient(){
#ifndef TSF_TEST_BASELINE
        active=nullptr; effectBlock=99;
#endif
    }
    ~NoAmbient(){active=prev;effectBlock=old;}
};
static tsf* copyHandle(tsf* f){NoAmbient no;return tsf_copy(f);}
static void closeHandle(tsf* f){NoAmbient no;tsf_close(f);}
using Bytes=std::vector<uint8_t>;
static void word(Bytes &b,uint16_t x){b.push_back(x&255);b.push_back(x>>8);}
static void dword(Bytes &b,uint32_t x){word(b,x&65535);word(b,x>>16);}
static void name(Bytes &b,const char *s){for(unsigned i=0;i<20;++i)b.push_back(i<std::strlen(s)?s[i]:0);}
static void four(Bytes &b,const char *s){for(unsigned i=0;i<4;++i)b.push_back(s[i]);}
static void append(Bytes &b,const Bytes &v){b.insert(b.end(),v.begin(),v.end());}
static void chunk(Bytes &b,const char* id,const Bytes& data){check(!(data.size()&1),"even chunk");four(b,id);dword(b,(uint32_t)data.size());append(b,data);}
static void preset(Bytes& b,const char*s,int bag){name(b,s);word(b,0);word(b,0);word(b,bag);dword(b,0);dword(b,0);dword(b,0);}
static void bag(Bytes& b,int gen){word(b,gen);word(b,0);}
static void gen(Bytes& b,int op,int val){word(b,op);word(b,(uint16_t)val);}
static void inst(Bytes& b,const char* s,int idx){name(b,s);word(b,idx);}
static void sample(Bytes& b,const char*s,int start,int end,int beginLoop,int endLoop){
    name(b,s); dword(b,start);dword(b,end);dword(b,beginLoop);dword(b,endLoop);dword(b,44100);
    b.push_back(69); b.push_back(0);word(b,0);word(b,1);
}
static Bytes makeBank(){
    Bytes pcm,sdta,pdta,body,bank;four(sdta,"sdta");four(pdta,"pdta");four(body,"sfbk");
    for(int i=0;i<1024;++i){int phase=i%128;int x=phase<64?phase:127-phase;word(pcm,(uint16_t)((x-32)*350));}
    for(int i=0;i<46;++i)word(pcm,0);
    chunk(sdta,"smpl",pcm);chunk(body,"LIST",sdta);
    Bytes phdr,pbag,pmod(10),pgen,ins,ibag,imod(10),igen,shdr;
    preset(phdr,"Synthetic",0);preset(phdr,"EOP",1);
    bag(pbag,0);bag(pbag,1);gen(pgen,41,0);gen(pgen,0,0);
    inst(ins,"Fixture",0);inst(ins,"EOI",1);
    bag(ibag,0);
    // Generator values force modulation, looping, and audible release.
    gen(igen,5,160);gen(igen,10,700);gen(igen,13,100);gen(igen,21,-12000);gen(igen,22,0);
    gen(igen,8,8500);gen(igen,38,-3000);gen(igen,54,1);gen(igen,53,0);
    bag(ibag,9);gen(igen,0,0);
    sample(shdr,"Tri",0,1024,128,896);sample(shdr,"EOS",1070,1070,1070,1070);
    chunk(pdta,"phdr",phdr);chunk(pdta,"pbag",pbag);chunk(pdta,"pmod",pmod);chunk(pdta,"pgen",pgen);
    chunk(pdta,"inst",ins);chunk(pdta,"ibag",ibag);chunk(pdta,"imod",imod);chunk(pdta,"igen",igen);chunk(pdta,"shdr",shdr);
    chunk(body,"LIST",pdta);chunk(bank,"RIFF",body);return bank;
}
struct Stream { const Bytes *b;size_t pos=0;unsigned reads=0,skips=0; };
static int readStream(void *ctx,void *dst,unsigned n){auto&s=*static_cast<Stream*>(ctx);++s.reads;size_t k=std::min<size_t>(n,s.b->size()-s.pos);std::memcpy(dst,s.b->data()+s.pos,k);s.pos+=k;return (int)k;}
static int skipStream(void *ctx,unsigned n){auto&s=*static_cast<Stream*>(ctx);++s.skips;if(n>s.b->size()-s.pos)return 0;s.pos+=n;return 1;}
static uint64_t digest=14695981039346656037ull;
static uint64_t caseDigest=14695981039346656037ull;
static void hash(const void *p,size_t n){auto*c=static_cast<const uint8_t*>(p);while(n--){auto x=*c++;digest=(digest^x)*1099511628211ull;caseDigest=(caseDigest^x)*1099511628211ull;}}
static tsf *load(const Bytes& bytes,unsigned path,const char *file) {
    tsf *f=nullptr;
#ifndef TSF_TEST_BASELINE
    const tsf_config config=configFor(*active);
    NoAmbient no;
    if(path==0) f=tsf_load_memory_configured(bytes.data(),(int)bytes.size(),&config);
    else if(path==1){Stream s{&bytes};tsf_stream stream{&s,readStream,skipStream};f=tsf_load_configured(&stream,&config);check(s.reads>12,"stream callback");}
    else f=tsf_load_filename_configured(file,&config);
#else
    if(path==0) f=tsf_load_memory(bytes.data(),(int)bytes.size());
    else if(path==1){Stream s{&bytes};tsf_stream stream{&s,readStream,skipStream};f=tsf_load(&stream);check(s.reads>12,"stream callback");}
    else f=tsf_load_filename(file);
#endif
    check(f!=nullptr,"load SF2");check(tsf_get_presetcount(f)==1,"one preset");check(std::strcmp(tsf_get_presetname(f,0),"Synthetic")==0,"preset name");return f;
}
static void setup(tsf*f,int rate,TSFOutputMode mode,TSFInterpolateMode interp){
    NoAmbient no;
    tsf_set_output(f,mode,interp,rate,-6.f);check(tsf_channel_set_presetindex(f,0,0)==1,"preset");
    check(tsf_channel_set_pan(f,0,.28f)==1,"pan"); check(tsf_channel_note_on(f,0,69,.8f)==1,"note on");
    check(tsf_active_voice_count(f)>0,"active");
}
static void render(tsf*f,unsigned n,unsigned ch,bool shorts,bool mix){
    NoAmbient no;
    double energy=0;
    if(shorts){
        std::vector<short> out(n*ch+4, (short)12345);if(mix)std::fill(out.begin()+2,out.end()-2,(short)41);
        tsf_render_short(f,out.data()+2,n,mix);
        check(out[0]==12345&&out[1]==12345&&out[out.size()-1]==12345&&out[out.size()-2]==12345,"short guard");
        for(unsigned i=2;i<out.size()-2;++i)energy+=std::abs((int)out[i]);hash(out.data()+2,n*ch*sizeof(short));
    }else{
        std::vector<float> out(n*ch+4,12345.f);if(mix)std::fill(out.begin()+2,out.end()-2,.01f);
        tsf_render_float(f,out.data()+2,n,mix);
        check(out[0]==12345.f&&out[1]==12345.f&&out[out.size()-1]==12345.f&&out[out.size()-2]==12345.f,"float guard");
        for(unsigned i=2;i<out.size()-2;++i){check(std::isfinite(out[i]),"finite");energy+=std::abs(out[i]);}hash(out.data()+2,n*ch*sizeof(float));
    }
    check(energy>0,"nonzero synthetic tone");
}
static void balanced(const Ledger &l){check(l.live.empty(),"allocation leak");check(l.adds==l.frees,"allocator balanced");}
int main(){
    auto bytes=makeBank();const char *filename="synthetic.sf2";FILE *file=std::fopen(filename,"wb");
    check(file&&std::fwrite(bytes.data(),1,bytes.size(),file)==bytes.size(),"write test bank");std::fclose(file);
    unsigned cases=0;
    for(int rate:{44100,48000})for(int b:{1,16,64})for(unsigned mode=0;mode<3;++mode){
        Ledger a,beta;tsf *x,*y,*copy;
        {Scope s(a,b);x=load(bytes,cases%3,filename);copy=copyHandle(x);check(copy!=nullptr,"copy"); setup(x,rate,(TSFOutputMode)mode,TSF_INTERP_CUBIC);}
        {Scope s(beta,64);y=load(bytes,(cases+1)%3,filename);setup(y,rate,(TSFOutputMode)mode,TSF_INTERP_LINEAR);}
        unsigned ch=(mode==(unsigned)TSF_MONO?1:2);caseDigest=14695981039346656037ull;
        {Scope s(a,b);render(x,117,ch,false,false);}
        {Scope s(beta,64);render(y,117,ch,false,false);}
        {Scope s(a,1);tsf_channel_set_pitchwheel(x,0,10000);render(x,257,ch,true,true);}
        {Scope s(beta,16);tsf_channel_midi_control(y,0,7,80);render(y,257,ch,false,true);}
        {Scope s(a,64);tsf_channel_note_off(x,0,69);render(x,333,ch,false,false);closeHandle(x);
            setup(copy,rate,(TSFOutputMode)mode,TSF_INTERP_CUBIC);render(copy,117,ch,false,false);tsf_reset(copy);closeHandle(copy);}
        {Scope s(beta,1);tsf_channel_note_off(y,0,69);render(y,333,ch,true,false);closeHandle(y);}
        balanced(a);balanced(beta);++cases;
        std::printf("case %u rate=%d block=%d mode=%u hash=%016llx allocA=%zu reallocA=%zu allocB=%zu reallocB=%zu\n",cases,rate,b,mode,(unsigned long long)caseDigest,a.adds,a.readds,beta.adds,beta.readds);
    }
    // Constructor failure paths only, no arbitrary corrupt sample offsets.
    Ledger l;
    {Scope s(l);uint8_t bad[12]={};check(!tsf_load_memory(bad,12),"reject bad header");
        check(!tsf_load_filename("missing-fixture.sf2"),"missing file"); l.failAfter=0;
        check(!tsf_load_memory(bytes.data(),(int)bytes.size()),"fail first allocation");l.failAfter=-1;}
    balanced(l);
    {Scope s(l);auto f=load(bytes,0,filename); l.failAfter=0;check(!copyHandle(f),"fail copy refcount");l.failAfter=-1;closeHandle(f);}
    balanced(l);
    // Exercise reallocation through channels and bounded voice storage.
    {Scope s(l);auto f=load(bytes,1,filename); auto copy=copyHandle(f);
        check(copy!=nullptr,"reverse copy");closeHandle(copy);
        check(tsf_channel_set_presetindex(f,0,0)==1,"channel zero");
        check(tsf_channel_set_presetindex(f,12,0)==1,"grow channel");
        check(tsf_set_max_voices(f,4)==1,"voice allocation");
        check(tsf_set_max_voices(f,12)==1,"grow voices");
        check(l.readds>=2,"nonnull realloc coverage");closeHandle(f);}
    balanced(l);
    for(long failAt=0;failAt<13;++failAt){
        Ledger failure;{Scope s(failure);failure.failAfter=failAt;
        auto f=tsf_load_memory(bytes.data(),(int)bytes.size());failure.failAfter=-1;
        check(!f,"expected failed load allocation");}balanced(failure);
    }
    {Scope s(l);auto f=load(bytes,0,filename);l.failAfter=1;
        check(!copyHandle(f),"fail copy handle after refcount");l.failAfter=-1;closeHandle(f);}
    balanced(l);
#ifndef TSF_TEST_BASELINE
    {Scope s(l);auto f=tsf_load_memory(bytes.data(),(int)bytes.size());check(f!=nullptr,"legacy constructor");closeHandle(f);}
    {Scope s(l);auto f=tsf_load_filename(filename);check(f!=nullptr,"default file constructor");closeHandle(f);}
    {Scope s(l);Stream data{&bytes};tsf_stream stream{&data,readStream,skipStream};
        auto f=tsf_load(&stream);check(f && data.reads>12,"default stream constructor");closeHandle(f);}
    balanced(l);
    {Scope s(l);auto config=configFor(l);config.allocator.allocate=nullptr;
        check(!tsf_load_memory_configured(bytes.data(),(int)bytes.size(),&config),"invalid configured allocator");
        config=configFor(l);l.block=0;
        check(!tsf_load_memory_configured(bytes.data(),(int)bytes.size(),&config),"invalid effect block");}
    balanced(l);
    // A config can outlive the constructor and be mutated by its owner.
    // Compare each invalid post-load value to its legal clamped equivalent.
    for(int invalid:{0,-1,65,std::numeric_limits<int>::min(),std::numeric_limits<int>::max()}){
        Ledger a,b; tsf *x,*y;
        {Scope s(a);x=load(bytes,0,filename);setup(x,48000,TSF_STEREO_INTERLEAVED,TSF_INTERP_CUBIC);}
        {Scope s(b);y=load(bytes,1,filename);setup(y,48000,TSF_STEREO_INTERLEAVED,TSF_INTERP_CUBIC);}
        a.block=invalid;b.block=std::max(1,std::min(64,invalid));
        NoAmbient no;
        std::vector<float> xf(2*131+4,12345.f),yf=xf;
        tsf_render_float(x,xf.data()+2,131);tsf_render_float(y,yf.data()+2,131);
        check(std::memcmp(xf.data(),yf.data(),xf.size()*sizeof(float))==0,"live invalid block float parity");
        check(xf[0]==12345.f&&xf[1]==12345.f&&xf[xf.size()-2]==12345.f&&xf.back()==12345.f,"live invalid block float guard");
        std::vector<short> xs(2*257+4,12345),ys=xs;
        tsf_render_short(x,xs.data()+2,257);tsf_render_short(y,ys.data()+2,257);
        check(xs==ys,"live invalid block short parity");
        check(xs[0]==12345&&xs[1]==12345&&xs[xs.size()-2]==12345&&xs.back()==12345,"live invalid block short guard");
        closeHandle(x);closeHandle(y);balanced(a);balanced(b);
    }
    std::puts("PASS live invalid effect-block mutations=5 (float/short clamp parity and guards)");
#endif
    std::printf("PASS TSF cases=%u digest=%016llx sf2bytes=%zu\n",cases,(unsigned long long)digest,bytes.size());
}
