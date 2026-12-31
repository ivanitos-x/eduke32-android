"""Exercise exact Polymer linked-view and sky-selection source without game files or GL.
Usage: python android/tests/PolymerLinkedSkyTest.py PATH_TO_NDK_LLVM_BIN
"""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
poly = (root / 'source/build/src/polymer.cpp').read_text(encoding='utf-8')
ndk = Path(sys.argv[1]).resolve()


def section(start, end):
    pos = poly.index(start)
    return poly[pos:poly.index(end, pos)]


stub = r'''
#include <stdint.h>
#include <stddef.h>
#define __ANDROID__ 1
#define ARRAY_SIZE(a) (sizeof(a)/sizeof(a[0]))
constexpr int MAXSECTORS=16,kPolymerLinkedWaterViews=2,kPolymerMagicWalls=8;
constexpr int GL_FRAMEBUFFER_EXT=1,GL_FRAMEBUFFER_BINDING_EXT=2,GL_DEPTH_WRITEMASK=3;
constexpr int GL_FRAMEBUFFER_COMPLETE_EXT=1,xdim=640,ydim=480;
constexpr bool GL_TRUE=true;
constexpr float DEFAULT_ARTSKY_ANGDIV=5;
using GLenum=unsigned; using GLuint=unsigned; using GLint=int; using GLboolean=bool;
struct _prrt { GLuint color,fbo; int xdim,ydim; };
struct Sector {int16_t ceilingpicnum,floorpicnum; uint16_t ceilingstat,floorstat;
               uint8_t ceilingpal,floorpal; int8_t ceilingshade,floorshade;} sector[MAXSECTORS];
int numsectors=MAXSECTORS,numwalls=16,depth=0,bound=99,fail=-1;
static bool depthWrite=false;
static unsigned flushes=0;
static void glBindFramebufferEXT(GLenum, GLuint value){bound=value;}
static void glGetIntegerv(GLenum, GLint *out){*out=bound;}
static void glGetBooleanv(GLenum,GLboolean *out){*out=depthWrite;}
static void glDepthMask(bool b){depthWrite=b;}
static void glFlush(){++flushes;}
static void *Bmemset(void *p,int value,unsigned n){volatile auto *b=(unsigned char*)p;while(n--) *b++=value;return p;}
template<class T>T min(T a,T b){return a<b?a:b;}
static void getpsky(int tile,int32_t *frac,void*,void*,void*){*frac=tile%3==0?0:(tile%3==1?65536:32768);}
static void polymer_getsky(int16_t,uint8_t,int8_t);
'''
sky = section('// The persistent sky selection', '// RENDER TARGETS')
linked = section('struct LinkedRoomTarget', '\n#endif\n\n// CONTROL')
select = section('static inline void androidSelectArtSky', '\n#endif')
getsky = section('static void polymer_getsky(int16_t picnum,', '\n\nvoid         polymer_drawsky')
checks = r'''
static bool polymer_prepareLinkedTarget(LinkedRoomTarget &t){
    int slot=int(&t-linkedRoomTargets); if(slot==fail)return false;
    t.texture={unsigned(10+slot),unsigned(20+slot),xdim,ydim};t.status=GL_FRAMEBUFFER_COMPLETE_EXT;return true;
}
static void polymer_freeLinkedTarget(LinkedRoomTarget &t,bool){t={};}
static LinkedSkySelection state(){return {cursky,curskypal,curskyshade,curskyangmul,
    androidSkyShadeSet,androidHasCeilingSky,prdidsky,androidSkyXPanning,androidSkyYPanning};}
static bool same(LinkedSkySelection a,LinkedSkySelection b){
    return a.tile==b.tile && a.pal==b.pal && a.shade==b.shade && a.angleMultiplier==b.angleMultiplier &&
        a.shadeSet==b.shadeSet && a.hasCeiling==b.hasCeiling && a.didSky==b.didSky &&
        a.xpanning==b.xpanning && a.ypanning==b.ypanning;}
static uint32_t rng=0x71804abc;
static uint32_t rnd(){rng=1664525*rng+1013904223;return rng;}
static void randomSky(){cursky=int16_t(rnd()%4096);curskypal=char(rnd());curskyshade=int8_t(rnd());
    curskyangmul=float(rnd()%1000)/32;androidSkyShadeSet=!!(rnd()&128);androidHasCeilingSky=!!(rnd()&64);
    prdidsky=!!(rnd()&32);androidSkyXPanning=uint8_t(rnd());androidSkyYPanning=uint8_t(rnd());}
static int test(){
    sector[0]={4,6,1,1,2,3,-4,-8};
    sector[1]={4,6,1,1,2,3,-9,-12};
    androidSelectArtSky(4,2,0,17,31);androidHasCeilingSky=true;prdidsky=true;
    LinkedSkySelection a=state();
    if(a.shade!=-9||a.angleMultiplier!=1||!a.shadeSet||a.xpanning!=17||a.ypanning!=31)return 1;
    int16_t seed=2;
    polymer_linkedViewSurfaceAlpha(0,0,true,85);
    if(!polymer_linkedViewBeginPortal(0,&seed,1)||bound!=20||!same(state(),a))return 2;
    androidSelectArtSky(6,3,0,121,21);androidHasCeilingSky=false;prdidsky=false;
    LinkedSkySelection b=state();
    if(b.shade!=-12||b.angleMultiplier!=0||b.hasCeiling||b.didSky||same(a,b))return 3;
    polymer_linkedViewSurfaceOpaque(1,1,true);
    if(polymer_linkedViewBeginPortal(1,&seed,1)||!same(state(),b)||bound!=20)return 4;
    polymer_linkedViewEnd();
    if(!same(state(),a)||bound!=99||linkedRoomCapture!=-1||!linkedRoomTargets[0].ready||linkedRoomSeedCount)return 5;
    fail=1;
    if(polymer_linkedViewBeginPortal(1,&seed,1)||!same(state(),a)||bound!=99)return 6;
    fail=-1;
    if(!polymer_linkedViewBeginPortal(1,&seed,1))return 7;
    androidSelectArtSky(4,2,0,199,222); // same tile and pal, different panning
    if(curskyshade!=-9||androidSkyXPanning!=199||androidSkyYPanning!=222)return 8;
    polymer_linkedViewReset();
    if(!same(state(),a)||bound!=99||linkedRoomCapture!=-1||linkedRoomTargets[1].ready)return 9;
    randomSky(); a=state();
    if(polymer_linkedViewBegin()||!same(state(),a))return 10;
    polymer_linkedViewEnd();polymer_linkedViewReset();
    if(!same(state(),a))return 11;
#ifdef EDUKE_ANDROID_VOIDSW
    if(!polymer_beginMagicWall(4,&seed)||!depthWrite||linkedRoomCapture!=2)return 12;
    randomSky();polymer_linkedViewReset();
    if(!same(state(),a)||depthWrite||bound!=99)return 13;
#endif
    for(int i=0;i<4096;++i){
        polymer_linkedViewReset();randomSky();a=state();
        int slot=i&1;polymer_linkedViewSurfaceOpaque(slot,0,false);
        if(!polymer_linkedViewBeginPortal(slot,&seed,1)||!same(state(),a))return 14;
        randomSky();b=state();
        // Failed nested begin must not overwrite the root save slot.
        if(polymer_linkedViewBeginPortal(slot,&seed,1)||!same(state(),b))return 15;
        if(i&2)polymer_linkedViewReset();else polymer_linkedViewEnd();
        if(!same(state(),a)||bound!=99)return 16;
        randomSky();a=state();polymer_linkedViewEnd();polymer_linkedViewReset();
        if(!same(state(),a))return 17;
    }
    return 0;
}
extern "C" int main(){return test();}
// These freestanding fixture functions are emitted by the compiler for plain data.
extern "C" void* memset(void*p,int v,unsigned long long n){return Bmemset(p,v,unsigned(n));}
extern "C" int _fltused=0;
'''
with tempfile.TemporaryDirectory(prefix='polymer-linked-sky-') as tmp:
    p=Path(tmp)
    (p/'test.cpp').write_text(stub+sky+linked+'\n'+select+'\n'+getsky+'\n'+checks,encoding='utf-8')
    for name,extra in [('shared',[]),('sw',['-DEDUKE_ANDROID_VOIDSW=1'])]:
        obj=f'{name}.obj';exe=f'{name}.exe'
        subprocess.run([str(ndk/'clang++.exe'),'--target=x86_64-pc-windows-msvc','-O2',
            '-ffreestanding','-fno-stack-protector','-mno-stack-arg-probe','-fno-exceptions',*extra,
            '-c','test.cpp','-o',obj],cwd=p,check=True)
        subprocess.run([str(ndk/'ld.lld.exe'),'-flavor','link','/entry:main','/subsystem:console',
            '/nodefaultlib',obj,f'/out:{exe}'],cwd=p,check=True)
        subprocess.run([str(p/exe)],cwd=p,check=True)
        print(f'{name}: 4096 nine-field state round trips plus real sky selection, failure, nested and reset cases passed')
