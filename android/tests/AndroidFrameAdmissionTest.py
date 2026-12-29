"""Replay actual SW and generated NBlood frame presentation with mocked focus epochs."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
cmake=Path(sys.argv[1]); generated=Path(sys.argv[2]);compiler=sys.argv[3] if len(sys.argv)>3 else 'cl'
def extract(s):
    a=s.index('void videoShowFrame(int32_t w)\n{')
    return s[a:s.index('\n}\n',a)+3]
with tempfile.TemporaryDirectory(prefix='frame-gate-') as tmp:
    work=Path(tmp)
    # Replay the same CMake generator function on the full actual prior NBlood
    # generated source; subsequent tests compile the resulting complete function.
    run=work/'generate.cmake'
    run.write_text('file(READ "'+generated.as_posix()+'" layer_contents)\n'
        'include("'+(root/'android/app/jni/nblood_frame_gate.cmake').as_posix()+'")\n'
        'nblood_guard_frame_admission(layer_contents)\n'
        'file(WRITE "'+(work/'nblood.cpp').as_posix()+'" "${layer_contents}")\n')
    subprocess.run([cmake,'-P',run],check=True)
    (work/'blood.inc').write_text(extract((work/'nblood.cpp').read_text()))
    (work/'sw.inc').write_text(extract((root/'source/build/src/sdlayer.cpp').read_text()))
    (work/'blood-original.inc').write_text(extract(generated.read_text()))
    old_sw=subprocess.check_output(['git','show','5b55da437:source/build/src/sdlayer.cpp'],cwd=root,text=True)
    (work/'sw-original.inc').write_text(extract(old_sw))
    fixture=work/'fixture.cpp'
    fixture.write_text(r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstddef>
#undef _WIN32 // native compiler host; test Android branches only
#define __ANDROID__ 1
#define USE_OPENGL 1
#define SDL_MAJOR_VERSION 2
#define DIAGNOSTICS 0
#define EDUKE32_TOUCH_DEVICES 1
#define UNREFERENCED_PARAMETER(x) (void)(x)
#define MICROPROFILE_SCOPEI(...)
#define LOG_F(...)
struct vec2_t {int x,y;};
struct SDL_PixelFormat {int BitsPerPixel;};
struct SDL_Surface {int w,h,pitch;void *pixels;SDL_PixelFormat *format;};
int surfacePixels[4];SDL_PixelFormat fmt{8};
SDL_Surface surface{1920,1080,1920,surfacePixels,&fmt},*sdl_surface=&surface;
int sdl_window=1,sdl_minimized=0,mobile_halted=0,appactive=1,bpp=32,nogl=0,palfadedelta=1;
int r_glfinish=1,r_finishbeforeswap=0,vsync_renderlayer=0,offscreenrendering=0,lockcount=0;
int mobile_video_reset_pending=0,xdim=1920,ydim=1080;
vec2_t sdl_resize{},destination{1920,1080};
struct {int r,g,b;}palfadergb{};
bool g_ImGuiFrameActive=true;
uint64_t token=1;
int loseAt=0,action=0,glCalls=0,finishes=0,swaps=0,presents=0,resets=0,updates=0,ui=0;
bool sameSurfaceRegain=false;
void lose(int stage) {
    if(loseAt==stage) {
        if(sameSurfaceRegain) token=(uint64_t(2)<<32)|1;
        else token=0;
    }
}
uint64_t SDL_AndroidDrawableToken(){return token;}
unsigned SDL_AndroidDrawableGeneration(){return unsigned(token);}
bool swGLCurrent(){return true;}
void AndroidPublishTouchMode(){}
void androidApplyPendingMode(){lose(1);}
SDL_Surface* SDL_GetWindowSurface(int){return &surface;}
vec2_t softsurface_getDestinationBufferResolution(){return destination;}
void fullscreen_tint_gl(int,int,int,int){++glCalls;lose(2);}
void fullscreen_tint_gl_blood(){++glCalls;}
void AndroidDrawControls(){++glCalls;}
void glsurface_blitBuffer(){++glCalls;lose(2);}
namespace ImGui {void Render(){} void* GetDrawData(){return nullptr;}}
void ImGui_ImplOpenGL3_RenderDrawData(void*){++ui;lose(3);}
void glFinish(){++finishes;lose(4);}
void androidTracePresent(){++presents;lose(5);}
void SDL_GL_SwapWindow(int){++swaps;lose(6);}
void SW_StartupTrace(const char*,...){}
void MicroProfileFlip(){lose(7);}
void polymost_resetState(){++resets;}
void glsurface_refresh(){++resets;}
void videoEndDrawing(){--lockcount;}
int SDL_MUSTLOCK(SDL_Surface*){return 0;}
int SDL_LockSurface(SDL_Surface*){return 0;}
void SDL_UnlockSurface(SDL_Surface*){}
void softsurface_blitBuffer(void*,uint32_t,size_t){lose(8);}
int SDL_UpdateWindowSurface(int){++updates;lose(9);return 0;}
#ifdef TEST_SW
#define EDUKE_ANDROID_VOIDSW 1
#ifdef BASELINE
#include "sw-original.inc"
#else
#include "sw.inc"
#endif
#else
#ifdef BASELINE
#include "blood-original.inc"
#else
#include "blood.inc"
#endif
#endif
void reset(int stage,bool regain,int glmode,int before,int finish,int sync)
{
 token=1;loseAt=stage;sameSurfaceRegain=regain;
 bpp=glmode?32:8;nogl=!glmode;g_ImGuiFrameActive=true;glCalls=finishes=swaps=presents=resets=updates=ui=0;
 r_glfinish=finish;r_finishbeforeswap=before;vsync_renderlayer=sync;
 sdl_surface=&surface; sdl_resize={};sdl_minimized=mobile_halted=0;appactive=1;
 mobile_video_reset_pending=0;
}
int main(int argc,char**){
 if(argc>1) {
    for(int mode=0;mode<3;++mode) for(int gm=0;gm<2;++gm) for(int uiEnabled=0;uiEnabled<2;++uiEnabled) {
        reset(0,false,gm,mode==0,mode!=2,mode==2?2:0);
        g_ImGuiFrameActive=uiEnabled; videoShowFrame(0);
        printf("%d %d %d %d %d %d %d %d\n",glCalls,finishes,swaps,presents,resets,updates,ui,g_ImGuiFrameActive);
    }
    return 0;
 }
 for(bool regain : {false,true})
 for(int mode=0;mode<3;++mode) {
    int before=mode==0,finish=mode!=2,sync=mode==2?2:0;
    reset(0,regain,1,before,finish,sync);
    videoShowFrame(0);
    assert(swaps==1 && presents==1 && resets==1 && finishes==1 && ui==1);
    // Java-side focus loss before SDL events or any frame GL work.
    reset(0,regain,1,before,finish,sync);token=0;
    videoShowFrame(0);assert(!swaps&&!finishes&&!glCalls&&!ui&&!resets);
    reset(2,regain,1,before,finish,sync);
    videoShowFrame(0);assert(!swaps&&!finishes&&!presents&&!resets);
    reset(3,regain,1,before,finish,sync);
    videoShowFrame(0);assert(!swaps&&!finishes&&!presents&&!resets && ui==1);
    reset(5,regain,1,before,finish,sync);
    videoShowFrame(0);assert(!swaps && !resets && presents==1 && finishes==(before||sync==2));
    reset(6,regain,1,before,finish,sync);
    videoShowFrame(0);assert(swaps==1 && !resets && finishes==(before||sync==2));
    reset(4,regain,1,before,finish,sync);
    videoShowFrame(0);assert(finishes==1 && swaps==(!(before||sync==2)) && !resets);
    reset(7,regain,1,before,finish,sync);
    videoShowFrame(0);assert(swaps==1 && finishes==1 && !resets);
    reset(8,regain,0,before,finish,sync);
    videoShowFrame(0);assert(!updates);
    reset(0,regain,0,before,finish,sync);
    videoShowFrame(0);assert(updates==1);
#ifdef TEST_SW
    reset(1,regain,1,before,finish,sync);
    videoShowFrame(0);assert(!glCalls&&!swaps&&!finishes&&!ui);
#endif
 }
 puts("PASS focus-only/same-surface epoch, UI/pre/post swap, optional finish, software blit");
}
'''.replace('#include <cstddef>','#include <cstddef>\n#include <initializer_list>'))
    for name,flags in [('blood',[]),('sw',['/DTEST_SW=1'])]:
        exe=work/(name+'.exe')
        subprocess.run([compiler,'/nologo','/std:c++17','/EHsc','/O2','/I'+tmp,*flags,str(fixture),'/Fe:'+str(exe)],cwd=work,check=True)
        subprocess.run([exe],cwd=work,check=True)
        baseline=work/(name+'-baseline.exe')
        subprocess.run([compiler,'/nologo','/std:c++17','/EHsc','/O2','/I'+tmp,'/DBASELINE=1',*flags,str(fixture),'/Fe:'+str(baseline)],cwd=work,check=True)
        original=subprocess.check_output([baseline,'normal'],cwd=work)
        actual=subprocess.check_output([exe,'normal'],cwd=work)
        assert original==actual,(name,original,actual)
        print('PASS',name,'normal presentation exact call counts across 12 mode/UI combinations')
    print('PASS full generated NBlood and SW videoShowFrame admission invariants')

