"""Compare the actual prior and current Redneck automap gesture adapter sources."""
from pathlib import Path
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parents[2]
rel='android/migration-0.12/redneck-shared-input.cpp'
baseline=subprocess.check_output(['git','show','a7eb37327fc2e768b6a9e1307092d90739376fb3:'+rel],cwd=root).decode().replace('\r\n','\n')
candidate=(root/rel).read_text()

def extract(s, old):
    state=s[s.index('static std::atomic<uint64_t> androidHeldButtons'):s.index('void AndroidMove(float')]
    begin='static void AndroidAccumulateLook' if old else '#include "android_map_gestures.inc"'
    gestures=s[s.index(begin):s.index('uint64_t AndroidHeldButtons(void)')]
    reset=s[s.index('void AndroidResetButtons(void)'):s.index('void AndroidBeginLevelTransition()')]
    return state+gestures+reset

fixture=r'''
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <random>
using std::clamp;
#include "android_map_gestures.h"
int16_t sintable[2048];
int xdim=2400,ydim=1080;
struct { bool scrollmode; } ud;
constexpr int TOUCH_SCREEN_BLANK_TAP=1;
namespace before {
#include "before.inc"
}
namespace after {
#include "after.inc"
}
int main()
{
    for(int i=0;i<2048;++i) sintable[i]=int16_t(lrint(sin(i*(3.141592653589793/1024))*16384));
    std::mt19937 rng(323);
    std::uniform_int_distribution<int32_t> coords(INT32_MIN,INT32_MAX);
    std::uniform_real_distribution<float> delta(-1.0f,1.0f);
    const float nan=std::numeric_limits<float>::quiet_NaN(), inf=std::numeric_limits<float>::infinity();
    const float values[]={0.f,.5f,2.f,1.f,.01f,100.f,-1.f,nan,inf,-inf};
    uint16_t oldz=768,newz=oldz;
    int32_t oldx=0,oldy=0,olda=0,newx=0,newy=0,newa=0;
    for(int i=0;i<250000;++i)
    {
        switch(rng()%12){
        case 0:case 1:{float z=(rng()%3)?values[rng()%10]:delta(rng)*4;before::AndroidMapZoom(z);after::AndroidMapZoom(z);break;}
        case 2:case 3:{float x=delta(rng),y=delta(rng);if(rng()%8==0)x=nan;if(rng()%8==0)y=inf;before::AndroidMapPan(x,y);after::AndroidMapPan(x,y);break;}
        case 4:{float a=(rng()%4)?delta(rng)*3.14159f:nan;before::AndroidMapRotate(a);after::AndroidMapRotate(a);break;}
        case 5:before::AndroidApplyMapZoom(&oldz);after::AndroidApplyMapZoom(&newz);break;
        case 6:case 7:before::AndroidApplyMapNavigation(&oldx,&oldy,&olda,oldz);after::AndroidApplyMapNavigation(&newx,&newy,&newa,newz);break;
        case 8:ud.scrollmode=!ud.scrollmode; break;
        case 9:xdim=320+int(rng()%4000);ydim=200+int(rng()%2000);oldx=newx=coords(rng);oldy=newy=coords(rng);olda=newa=int32_t(rng()%2048);oldz=newz=uint16_t(rng()%65536); break;
        case 10:before::AndroidResetButtons();after::AndroidResetButtons();break;
        case 11:{double a=delta(rng);before::AndroidAccumulateLook(before::androidPendingYaw,a);after::AndroidAccumulateLook(after::androidPendingYaw,a);break;}
        }
        assert(oldz==newz && oldx==newx && oldy==newy && olda==newa);
        assert(before::androidPendingMapZoom.load()==after::androidMapGestureState.pendingZoom.load());
        assert(before::androidPendingMapX.load()==after::androidMapGestureState.pendingX.load());
        assert(before::androidPendingMapY.load()==after::androidMapGestureState.pendingY.load());
        assert(before::androidPendingMapRotation.load()==after::androidMapGestureState.pendingRotation.load());
        assert(before::androidPendingYaw.load()==after::androidPendingYaw.load());
        assert(before::androidLookResetPending.load()==after::androidLookResetPending.load());
    }
    puts("Redneck current production gesture adapter: 250000 exact state/output comparisons passed");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)
    (path/'before.inc').write_text(extract(baseline,True))
    (path/'after.inc').write_text(extract(candidate,False))
    (path/'fixture.cpp').write_text(fixture)
    compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
    if compiler in ('cl','cl.exe'):
        cmd=[compiler,'/nologo','/EHsc','/std:c++17','/O2','/I'+str(root/'source/build/include'),'fixture.cpp',str(root/'android/app/jni/core_map_gestures.cpp'),'/Fe:test.exe']
        exe=path/'test.exe'
    else:
        cmd=[compiler,'-std=c++17','-O2','-I'+str(root/'source/build/include'),'fixture.cpp',str(root/'android/app/jni/core_map_gestures.cpp'),'-o','test']
        exe=path/'test'
    subprocess.run(cmd,cwd=path,check=True)
    subprocess.run([exe],cwd=path,check=True)
