"""Exact329 texture-cache key and header reader parity (no real cache files/GL)."""
from hashlib import sha256
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
old=subprocess.check_output(["git","show","ac54ad41c:source/build/src/texcache.cpp"],cwd=root).decode()
new=(root/"source/build/src/texcache.cpp").read_text()
def span(s,start):
    a=s.index(start);return s[a:s.index("\n}\n",a)+3]
k="char const * texcache_calcid(";h="int texcache_readtexheader("
a,b=span(old,k),span(old,h)
assert sha256(a.encode()).hexdigest()=="05e4c58212b2011d79d89a652a15dd70f32d03222cd0f71a9f32a98f5bd8c9b5"
assert sha256(b.encode()).hexdigest()=="0efa4b1d6b37cf4163635dc9e905e544625eb0b63be7b087d4513152d670f8c5"
fixture=r"""
#include "build.h"
#include "hightile.h"
#include "xxhash_config.h"
#include "android_texture_cache_policy.h"
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
namespace loguru { void log_and_abort(int,char const*,char const*,unsigned,char const*,...){std::abort();} }
static void require(bool ok){if(!ok){std::puts("texture-cache parity failed");std::abort();}}
#define TEXCACHEMAGIC "LZ41"
#define FAIL(x) { err = x; goto failure; }
struct Entry { int offset; }; static Entry entry{4096};
struct { int hashes=0; Entry*entries[1]{&entry}; int dataFilePos=-1; } texcache;
static int r_downsize,glusetexcache,gltexmaxsize;
glinfo_t glinfo{};
static int enabled,hashIndex,failRead,readCalls,hashCalls;
static texcacheheader input;
static char lastLog[512];
static bool texcache_enabled(){return enabled;}
static int hash_find(int*,const char*){++hashCalls;return hashIndex;}
static int texcache_readdata(void*out,int n){++readCalls;require(n==sizeof(input));std::memcpy(out,&input,failRead?7:n);texcache.dataFilePos+=failRead?7:n;return failRead;}
#undef LOG_F
#define LOG_F(level,...) std::snprintf(lastLog,sizeof(lastLog),__VA_ARGS__)
@OLDKEY@
@OLDHEADER@
#define __ANDROID__ 1
@NEWKEY@
@NEWHEADER@
#undef __ANDROID__
static uint64_t digest=1469598103934665603ULL;
static void add(const void* data,size_t n){const auto*p=static_cast<const uint8_t*>(data);for(size_t i=0;i<n;++i){digest^=p[i];digest*=1099511628211ULL;}}
struct Result {texcacheheader header;int status,position,reads,hashes;char log[512];};
static Result call(int(*fn)(const char*,texcacheheader*,int),int model){
    Result a{};std::memset(&a.header,0x5b,sizeof(a.header));texcache.dataFilePos=-5;readCalls=hashCalls=0;std::memset(lastLog,0,sizeof(lastLog));a.status=fn("id",&a.header,model);a.position=texcache.dataFilePos;a.reads=readCalls;a.hashes=hashCalls;std::memcpy(a.log,lastLog,sizeof(a.log));return a;
}
static void check(int model){
    auto a=call(legacyHeader,model);auto b=call(candidateHeader,model);
    require(!std::memcmp(&a,&b,sizeof(a)));add(&a,sizeof(a));
}
int main(){
    std::mt19937 rng(329);
    for(int n=0;n<10000;++n){
        char file[BMAX_PATH+3],x[32],y[32],alias[BMAX_PATH+3];
        size_t len=n%(BMAX_PATH+2);for(size_t i=0;i<len;++i)file[i]=char(1+rng()%255);file[len]=0;
        int size=int(rng()),method=int(rng());char effect=char(rng());
        require(legacyKey(x,file,size,method,effect)==x&&candidateKey(y,file,size,method,effect)==y&&!std::strcmp(x,y));
        std::strcpy(alias,file);require(candidateKey(alias,alias,size,method,effect)==alias&&!std::strcmp(x,alias));add(x,std::strlen(x)+1);
    }
    uint64_t cases=0;
    enabled=1;hashIndex=0;failRead=0;
    for(int magic=0;magic<2;++magic)for(int flags=0;flags<128;++flags)
    for(int model:{-1,0,1})for(int quality:{-1,0,1,3})for(int down:{0,1})
    for(int compression:{0,1,2,3})for(int max:{0,9,13})for(bool npot:{false,true})
    for(int x:{-1,0,1,512,513,8192,8193})for(int y:{0,1,512,513,8193}){
        std::memcpy(input.magic,magic?"LZ41":"BAD!",4);input.flags=flags;input.xdim=x;input.ydim=y;input.quality=quality;
        r_downsize=down;glusetexcache=compression;gltexmaxsize=max;glinfo.texnpot=npot;check(model);++cases;
    }
    // Exact reader early exits and partial read mutations, including missing hash entry.
    for(int en=0;en<2;++en)for(int idx:{-1,0})for(bool present:{false,true})for(int fr=0;fr<2;++fr){
        enabled=en;hashIndex=idx;texcache.entries[0]=present?&entry:nullptr;failRead=fr;check(0);++cases;
    }
    std::printf("PASS 10000 texture key+alias comparisons, %llu exact header outcomes/read cursor/log traces, digest %016llx\n",(unsigned long long)cases,(unsigned long long)digest);
}
"""
fixture=fixture.replace("@OLDKEY@",a.replace("texcache_calcid(","legacyKey(")).replace("@OLDHEADER@",b.replace("texcache_readtexheader(","legacyHeader(")).replace("@NEWKEY@",span(new,k).replace("texcache_calcid(","candidateKey(")).replace("@NEWHEADER@",span(new,h).replace("texcache_readtexheader(","candidateHeader("))
with tempfile.TemporaryDirectory(prefix="texcache-policy-") as d:
    work=Path(d);test=work/"texcache.cpp";test.write_text(fixture)
    build=root/"source/build";inc=["/I"+str(build/"include"),"/I"+str(root/"source/glad/include")]
    cl=sys.argv[1] if len(sys.argv)>1 else "cl"
    subprocess.run([cl,"/nologo","/O2","/J","/TC","/c",*inc,str(build/"src/xxhash.c"),"/Fo:xxhash.obj"],cwd=work,check=True)
    support=[str(build/"src"/x) for x in ("smmalloc.cpp","smmalloc_generic.cpp","smmalloc_tls.cpp")]
    subprocess.run([cl,"/nologo","/O2","/J","/EHsc","/std:c++17","/DUSE_OPENGL=1","/DNOASM=1",*inc,str(test),str(root/"android/app/jni/core_texture_cache_policy.cpp"),"xxhash.obj",*support,"/Fe:texcache.exe"],cwd=work,check=True)
    subprocess.run([str(work/"texcache.exe")],cwd=work,check=True,timeout=90)
