"""Exhaustive signed/unsigned key serialization, exact331 source and hot formatting benchmark."""
from hashlib import sha256
from pathlib import Path
import subprocess,sys,tempfile
from statistics import median
root=Path(__file__).resolve().parents[2]
old=subprocess.check_output(["git","show","e4bbb92d:source/build/src/polymer.cpp"],cwd=root).decode()
new=(root/"source/build/src/polymer.cpp").read_text()
sourcekey='    Bsprintf(propstr, "%d_%d", tilenum, pal);'
wrapped='#ifdef __ANDROID__\n    AndroidPolymerBucketKey(propstr, tilenum, pal);\n#else\n'+sourcekey+'\n#endif'
include='#ifdef __ANDROID__\n#include "android_polymer_bucket_key.h"\n#endif\n'
assert new.count(wrapped)==1 and new.count(include)==1
assert new.replace(wrapped,sourcekey).replace(include,"")==old,"Bucket lookup/allocation/lifetime code changed"
a=old.index('static _prbucket*   polymer_findbucket(');b=old.index('\n}\n',a)+3
assert sha256(old[a:b].encode()).hexdigest()=="a368fa246bcaa82fa8ec66eb6f611c59fd85c285bc284b9fb9786716d57d993b"
fixture=r"""
#include "android_polymer_bucket_key.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <random>
#include <chrono>
#include <algorithm>
#include <climits>
static void require(bool ok){if(!ok){std::puts("bucket key parity failed");std::abort();}}
static volatile uint64_t result;
struct Key {int16_t tile; char pal;};
static void legacy(char(&key)[16],int16_t tile,char pal){std::sprintf(key,"%d_%d",tile,pal);}
static unsigned checksum(const char *p){unsigned x=0;for(;*p;++p)x=(x*33)^uint8_t(*p);return x;}
template<bool candidate> static double benchmark(const std::vector<Key>& keys){
    auto start=std::chrono::steady_clock::now();uint64_t sum=0;
    for(int repeat=0;repeat<4;++repeat)for(auto k:keys){char out[16];if constexpr(candidate)AndroidPolymerBucketKey(out,k.tile,k.pal);else legacy(out,k.tile,k.pal);sum+=checksum(out);}
    auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();result=sum;return ms;
}
int main(){
    for(int t=INT16_MIN;t<=INT16_MAX;++t)for(unsigned p=0;p<256;++p){
        struct Guarded{char pre[4],key[16],post[4];} a,b;
        std::memset(&a,0x6a,sizeof(a));std::memset(&b,0x6a,sizeof(b));
        char pal=static_cast<char>(uint8_t(p));
        legacy(a.key,int16_t(t),pal);AndroidPolymerBucketKey(b.key,int16_t(t),pal);
        require(!std::memcmp(&a,&b,sizeof(a)));
    }
    std::printf("PASS char %s: 16777216 exact complete buffer comparisons incl guards\n",CHAR_MIN<0?"signed":"unsigned");
    std::mt19937 rng(332);
    std::vector<Key> keys;keys.reserve(32768);
    for(int i=0;i<32768;++i){int16_t t=i%4?int16_t(rng()%30720):int16_t(rng());char pal=char(i%4?rng()%32:rng());keys.push_back({t,pal});}
    std::vector<double> old,newv;uint64_t sum=0;
    for(int i=0;i<8;++i){
        double a,b;if(i%2){b=benchmark<true>(keys);sum=result;a=benchmark<false>(keys);require(sum==result);}
        else{a=benchmark<false>(keys);sum=result;b=benchmark<true>(keys);require(sum==result);}
        old.push_back(a);newv.push_back(b);std::printf("sample %d %.3f %.3f\n",i,a,b);
    }
    std::sort(old.begin(),old.end());std::sort(newv.begin(),newv.end());
    std::printf("median formatting+checksum ms: %.3f %.3f checksum %llu\n",
                (old[3]+old[4])*.5,(newv[3]+newv[4])*.5,(unsigned long long)sum);
}
"""
cl=sys.argv[1] if len(sys.argv)>1 else "cl"
with tempfile.TemporaryDirectory(prefix="polymer-bucket-key-") as d:
    w=Path(d);h=w/"parity.cpp";h.write_text(fixture)
    for mode,flags in (("signed",[]),("unsigned",["/J"])):
        out=w/(mode+".exe")
        subprocess.run([cl,"/nologo","/O2","/EHsc","/std:c++17","/D_CRT_SECURE_NO_WARNINGS",*flags,
                        "/I"+str(root/"source/build/include"),str(h),"/Fe:"+str(out)],cwd=w,check=True)
        subprocess.run([str(out)],cwd=w,check=True,timeout=180)
