"""Actual Duke FPS limiter with synthetic clock and native-admission budget."""
from pathlib import Path
import ctypes
import _ctypes
import sys
import subprocess
import tempfile

root=Path(__file__).resolve().parents[2]
llvm=Path(sys.argv[1])
def fn(path,signature):
    s=(root/path).read_text(encoding='utf8')
    i=s.index(signature)
    return s[i:s.index('\n}',i)+2]
src="""
#define __ANDROID__ 1
using uint64_t = unsigned long long;
extern "C" int _fltused=0;
static uint64_t now,g_frameDelay;
static int r_maxfps,remaining;
static double refreshfreq,hz;
uint64_t timerGetNanoTicks(){return now;}
uint64_t timerGetNanoTickRate(){return 1000000000;}
uint64_t tabledivide64(uint64_t n,int d){return n/d;}
double AndroidGetDisplayRefreshRate(){return hz;}
int SDL_AndroidResumeFramesRemaining(){return remaining;}
bool AndroidProbeEnabled(){return false;}
#define LOG_F(...)
void idle(int){}
"""
src+=fn('source/build/include/baselayer.h','static inline uint64_t calcFrameDelay(')
src+='\n'+fn('source/build/src/baselayer.cpp','int engineFPSLimit(bool const throttle)')
src+="""
extern "C" __declspec(dllexport) int run(int cap,int panel,int normal,int testRate,int menu,int abortEarly)
{
    r_maxfps=cap;hz=panel;now=0;remaining=0;
    const uint64_t normalStep=normal?timerGetNanoTickRate()/normal:0;
    const uint64_t testStep=testRate?timerGetNanoTickRate()/testRate:0;
    if(normal) {
        if(engineFPSLimit(menu)||g_frameDelay!=normalStep)return 1;
        now=normalStep;
        if(!engineFPSLimit(menu))return 2;
    } else if(!engineFPSLimit(menu)||g_frameDelay)return 3;
    remaining=4;
    // Real focus gain: budget counts admitted swaps, not polling calls.
    int frames=abortEarly?1:4;
    for(int i=0;i<frames;i++) {
        if(testRate) {
            if(engineFPSLimit(menu)||g_frameDelay!=testStep)return 4;
            if(remaining!=4-i)return 5;
            now+=testStep-1;
            if(engineFPSLimit(menu)||remaining!=4-i)return 6;
            ++now;
            if(!engineFPSLimit(menu)||engineFPSLimit(menu))return 7;
        } else if(!engineFPSLimit(menu))return 8;
        --remaining; // corresponding SDL admission
    }
    remaining=0; // four swaps consumed, or loss/pause cleared budget
    if(normal) {
        if(engineFPSLimit(menu)||g_frameDelay!=normalStep)return 9;
        now+=normalStep-1;
        if(engineFPSLimit(menu))return 10;
        ++now;
        if(!engineFPSLimit(menu))return 11;
    } else if(!engineFPSLimit(menu)||g_frameDelay)return 12;
    if(r_maxfps!=cap||refreshfreq!=panel)return 13;
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp);(p/'test.cpp').write_text(src)
    tests=0
    for enabled in (False,True):
        flags=['-DEDUKE_TEST_SHADE_RESUME_60=1'] if enabled else []
        subprocess.run([llvm/'clang.exe','--target=x86_64-pc-windows-msvc','-O2','-c','test.cpp','-o','test.obj',*flags],cwd=p,check=True)
        subprocess.run([llvm/'ld.lld.exe','-flavor','link','/dll','/noentry','/nodefaultlib','/out:test.dll','test.obj'],cwd=p,check=True)
        for cap,panel,normal in [(-2,90,0),(0,90,1000),(-1,90,90),(-1,30,30),(30,90,30),(59,120,59),(60,90,60),(120,90,120)]:
            effective=min(normal or 60,60) if enabled else normal
            for menu in (0,1):
                for abort in (0,1):
                    lib=ctypes.CDLL(str(p/'test.dll'))
                    try:
                        rc=lib.run(cap,panel,normal,effective,menu,abort)
                        assert rc==0,(enabled,cap,panel,normal,effective,menu,abort,rc)
                        tests+=1
                    finally:_ctypes.FreeLibrary(lib._handle)
    print(f'PASS {tests} actual limiter cases: opt-in/off, lower caps, return to original, early pause')
