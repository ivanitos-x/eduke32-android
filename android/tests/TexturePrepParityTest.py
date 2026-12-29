"""Exact caller-owned texture prep parity and complete-texture host benchmark."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[2]
poly=(root/'source/build/src/polymost.cpp').read_text()
tiles=(root/'source/build/src/tiles.cpp').read_text()
def old_function(src,name):
    pos=src.index(name,src.index('#else',src.index('EDukeTextureFixTransparency' if 'fixtransparency' in name else 'EDukeTextureConvertArtRGB')))
    return src[pos:src.index('\n}',pos)+2]
fix=old_function(poly,'static void fixtransparency(').replace('static void fixtransparency','__declspec(noinline) void oldFix')
art=old_function(tiles,'void artConvertRGB(').replace('void artConvertRGB','__declspec(noinline) void oldArt').replace('int32_t const sizy)','int32_t const sizy, const uint8_t *palette)')
start=poly.index('            if ((!(dameth & DAMETH_CLAMPED)) || facen) //Duplicate texture pixels')
end=poly.index('\n#endif',start)
wrap=poly[start:end]
fixture=r'''
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <random>
#include "android_texture_prep.h"
using bssize_t=ptrdiff_t;
using coltype=struct { uint8_t r,g,b,a; };
using palette_t=struct { uint8_t r,g,b,f; };
struct vec2_t { int32_t x,y; };
struct GLInfo { bool bgra; };
enum { DAMETH_MASKPROPS=3, DAMETH_CLAMPED=4 };
using std::min;
#define Bmemcpy memcpy
#define swapchar(a,b) std::swap(*(a),*(b))
'''+fix+'\n'+art+r'''
__declspec(noinline) void oldPrepare(coltype* pic, vec2_t tsiz,vec2_t siz,int dameth,int facen,bool bgr)
{
    GLInfo glinfo{bgr};
'''+wrap+r'''
}
static void fail(const char *name, int w,int h,int s,int row,int flags) {
    fprintf(stderr,"FAIL %s %d %d %d %d flags=%d\n",name,w,h,s,row,flags); exit(1);
}
int main() {
    std::mt19937 rng(0x943278u);
    uint8_t pal[768];
    for(auto &v:pal)v=uint8_t(rng());
    int tests=0;
    for(int trial=0;trial<4096;++trial) {
        int w=1+(rng()%127),h=1+(rng()%127);
        int sw=1,sh=1;while(sw<w)sw*=2;while(sh<h)sh*=2;
        if(trial%4==0){sw=w;sh=h;}
        if(trial%13==0){w=1;h=1;sw=1;sh=1;}
        int flags=trial%8,facen=trial%3==0,bgra=trial%2;
        const size_t n=size_t(sw)*sh;
        std::vector<coltype> a(n+32),b(n+32);
        for(auto &p:a)p={uint8_t(rng()),uint8_t(rng()),uint8_t(rng()),uint8_t(trial%5==0?0:trial%7==0?255:rng()%3?255:0)};
        b=a;
        oldFix(a.data()+16,{w,h},{sw,sh},flags);
        EDukeTextureFixTransparency(b.data()+16,w,h,sw,sh,flags&3,flags&4);
        if(memcmp(a.data(),b.data(),a.size()*4))fail("alpha",w,h,sw,sh,flags);
        std::vector<uint8_t> indices(size_t(w)*h);
        for(auto &i:indices)i=uint8_t(rng());
        oldArt(reinterpret_cast<palette_t*>(a.data()+16),indices.data(),sw,w,h,pal);
        EDukeTextureConvertArtRGB(b.data()+16,indices.data(),pal,sw,w,h);
        if(memcmp(a.data(),b.data(),a.size()*4))fail("ART",w,h,sw,sh,flags);
        oldPrepare(a.data()+16,{w,h},{sw,sh},flags,facen,bgra);
        EDukeTexturePrepareReplacement(b.data()+16,w,h,sw,sh,!(flags&4)||facen,!bgra);
        if(memcmp(a.data(),b.data(),a.size()*4))fail("wrapping",w,h,sw,sh,flags);
        tests+=3;
    }
    printf("PASS %d exact parity calls, full texture+padding/canaries\n",tests);
    // Interleave old/new full-texture batches; copy/preparation excluded from timing.
    using clock=std::chrono::steady_clock;
    for(int size:{64,256,1024,2048}) {
        int w=size*3/4+1,h=size*3/4+1;
        size_t n=size_t(size)*size;
        std::vector<coltype> original(n),a(n),b(n);
        std::vector<uint8_t> inds(size_t(w)*h);
        for(auto &v:inds)v=uint8_t(rng());
        for(auto &p:original)p={uint8_t(rng()),uint8_t(rng()),uint8_t(rng()),uint8_t(rng()%4?255:0)};
        std::vector<double> oldTimes,newTimes;
        for(int round=0;round<15;++round){
            double elapsed[2]={};
            int repeats=size<=64?128:size<=256?32:size<=1024?4:2;
            for(int repeat=0;repeat<repeats;++repeat)for(int branch=0;branch<2;++branch){
                int mode=(branch+round+repeat)%2;
                auto &p=mode?b:a;
                memcpy(p.data(),original.data(),n*4);
                auto t=clock::now();
                if(mode){
                    EDukeTextureConvertArtRGB(p.data(),inds.data(),pal,size,w,h);
                    EDukeTexturePrepareReplacement(p.data(),w,h,size,size,true,true);
                    EDukeTextureFixTransparency(p.data(),w,h,size,size,true,true);
                }else{
                    oldArt(reinterpret_cast<palette_t*>(p.data()),inds.data(),size,w,h,pal);
                    oldPrepare(p.data(),{w,h},{size,size},0,0,false);
                    // Actual use: padding before transparent-color fix.
                    oldFix(p.data(),{w,h},{size,size},7);
                }
                elapsed[mode]+=std::chrono::duration<double,std::micro>(clock::now()-t).count();
            }
            if(memcmp(a.data(),b.data(),n*4))fail("benchmark parity",w,h,size,size,7);
            oldTimes.push_back(elapsed[0]/repeats);
            newTimes.push_back(elapsed[1]/repeats);
        }
        std::sort(oldTimes.begin(),oldTimes.end());std::sort(newTimes.begin(),newTimes.end());
        double old=oldTimes[7],now=newTimes[7];
        printf("%4dx%4d old %.2f us, shared %.2f us, ratio %.3f\n",size,size,old,now,now/old);
        // More than 10% repeatable regression is unacceptable even on cold load.
        if(now>old*1.10)return 2;
    }
}
'''
with tempfile.TemporaryDirectory() as folder:
    d=Path(folder);cpp=d/'fixture.cpp';cpp.write_text(fixture)
    exe=d/'fixture.exe'
    subprocess.run(['cl','/nologo','/std:c++17','/O2','/EHsc',f'/I{root}/source/build/include',
                    str(cpp),str(root/'android/app/jni/core_texture_prep.cpp'),f'/Fe{exe}'],cwd=d,check=True)
    subprocess.run([exe],check=True)
