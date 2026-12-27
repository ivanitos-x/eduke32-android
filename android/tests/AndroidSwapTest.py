"""Host regression for SDL Android lifecycle during an indefinitely stalled swap.
Run with CLAP Python and the NDK LLVM bin directory as the argument on Windows.
"""
from pathlib import Path
from threading import Event, Lock, Thread
import ctypes as c
import subprocess, sys, tempfile
from clap.logs import analyze

root = Path(__file__).resolve().parents[1]
llvm = Path(sys.argv[1])
def file_body(path, marker):
    text = path.read_text()
    start = text.index(marker)
    return text[start:text.index('\n}', start)+2]+'\n'

def body(file, marker):
    return file_body(root/'SDL/src'/file, marker)

src = """
#define SDL_VIDEO_OPENGL_EGL 1
#define SDL_WINDOW_OPENGL 2
#define SDL_TRUE 1
#define SDL_FALSE 0
#define NULL 0
#define EGL_NO_SURFACE 0
#define SDL_RENDER_DEVICE_RESET 1
#define SDL_WINDOWEVENT_FOCUS_GAINED 11
#define SDL_WINDOWEVENT_FOCUS_LOST 10
#define SDL_JAVA_INTERFACE(x) x
#define JNIEXPORT __declspec(dllexport)
#define JNICALL
#define _THIS SDL_VideoDevice *_this
typedef int SDL_bool,EGLSurface,EGLContext,SDL_GLContext,ANativeWindow;
typedef int EGLint,SDL_atomic_t,Uint32;
typedef unsigned long long Uint64;
typedef struct {int android_bind_error; void *(*eglGetProcAddress)(const char *);} EGLData;
typedef struct {EGLData *egl_data;} SDL_VideoDevice;
static EGLData errors;
static SDL_VideoDevice device={&errors};
static int bindError;
#define EGL_SUCCESS 0
#define EGL_BAD_SURFACE 1
#define EGL_BAD_NATIVE_WINDOW 2
#define EGL_CONTEXT_LOST 3
#define EGL_BAD_CONTEXT 4
#define SDL_AtomicGet(a) (*(a))
#define SDL_AtomicSet(a,v) (*(a)=(v))
#define DECLSPEC JNIEXPORT
#define SDLCALL
static SDL_atomic_t android_focus_lost,android_paused,android_focus_serial,android_swap_probe,android_resume_budget,android_frame_epoch;
static int SDL_AtomicCAS(SDL_atomic_t *a,int old,int val){if(*a!=old)return 0;*a=val;return 1;}
#define SDL_SemPost(s) (0)
#define SDL_AtomicAdd(a,v) (*(a)+=(v))
typedef ANativeWindow *NativeWindowType;
typedef int JNIEnv,jclass,jint,jboolean;
typedef float jfloat;
int _fltused;
typedef struct {int type;} SDL_Event;
typedef struct {int surface_invalid,backup_done,egl_surface,egl_context;
 ANativeWindow *native_window,*pending_window;int drawable_generation;} SDL_WindowData;
typedef struct {int flags;SDL_WindowData *driverdata;} SDL_Window;
static int windows[]={1,2,3,4,5}, idx, fail;
static SDL_WindowData data={0,0,1,7,windows,0,1};
static SDL_Window win={2,&data},*Android_Window=&win;
static int (*call)(int);
JNIEXPORT void init(int (*cb)(int)){call=cb;}
#define SDL_LockMutex(m) call(100)
#define SDL_UnlockMutex(m) call(101)
#define SDL_EGL_SwapBuffers(v,s) call(200+s)
#define Android_JNI_GetNativeWindow() (windows+(++idx))
#define Android_OnTouch(w,d,f,a,x,y,p) call(a)
#define SDL_SendWindowEvent(w,e,a,b) call(e)
#define ANDROID_LOG_INFO 4
#define ANDROID_LOG_VERBOSE 2
#define ANDROID_LOG_ERROR 6
#define EGL_TICKS 1000000
#define SDL_EGL_DISPLAY_EXTENSION 1
static int probeLogs,probeQueries,probeProcs,probeExtension;
static Uint64 probeTick;
static int logProbe(int level,const char *tag,const char *fmt,...) { if(tag[0]=='E')++probeLogs;return 0; }
#define __android_log_print(...) logProbe(__VA_ARGS__)
#define SDL_GetPerformanceCounter() (++probeTick)
#define SDL_GetPerformanceFrequency() EGL_TICKS
#define SDL_EGL_HasExtension(v,t,e) (++probeQueries,probeExtension)
static void *probeProc(const char *s){++probeProcs;return (void *)1;}
JNIEXPORT void setProbeExtension(int enabled){probeExtension=enabled;errors.eglGetProcAddress=probeProc;}
JNIEXPORT int getProbeLogs(void){return probeLogs;}
JNIEXPORT int getProbeQueries(void){return probeQueries;}
JNIEXPORT int getProbeProcs(void){return probeProcs;}
#define SDL_SetError(...)
#define SDL_GetVideoDevice() (&device)
#define SDL_EGL_DestroySurface(v,s) call(300+s)
#define ANativeWindow_release(w) call(400+*(w))
#define SDL_EGL_CreateSurface(v,w) (fail ? 0 : call(500+*(w)))
#define SDL_GL_GetCurrentContext() 7
#define SDL_GL_MakeCurrent(w,ctx) ((ctx) && bindError ? (errors.android_bind_error=bindError,-1) : call(600+(ctx)))
#define SDL_GL_CreateContext(w) 8
#define SDL_PushEvent(e) call(700)
"""
video='video/android/SDL_android'
src += body('core/android/SDL_android.c','DECLSPEC Uint32 SDLCALL SDL_AndroidDrawableGeneration(')
src += body('core/android/SDL_android.c','DECLSPEC Uint64 SDLCALL SDL_AndroidDrawableToken(')
for marker in ('static void Android_ClearResumeBudget(', 'static void Android_ArmResumeBudget(', 'int Android_ResumeBudgetToken(', 'void Android_ResumeFrameAdmitted(', 'DECLSPEC int SDLCALL SDL_AndroidResumeFramesRemaining(', 'Uint32 Android_SwapProbeSerial('):
    src += body('core/android/SDL_android.c',marker)
src += body(video+'gl.c','static int Android_ProbeSwap(')
src += body(video+'gl.c' ,'int Android_GLES_SwapWindow(')
for name in ('onNativeTouch','nativeFocusChanged','nativeSetSwapProbe','nativePause','nativeResume','onNativeSurfaceDestroyed',
             'onNativeSurfaceCreated','onNativeSurfaceChanged'):
    marker='JNIEXPORT void JNICALL SDL_JAVA_INTERFACE('+name+')('
    text=(root/'SDL/src/core/android/SDL_android.c').read_text()
    start=text.rindex(marker)
    src+=text[start:text.index('\n}',start)+2]+'\n'
for marker in ('static SDL_bool android_replace_surface(', 'static void android_egl_context_restore(',
               'static void android_egl_context_backup(SDL_Window *window)\n{'):
    src+=body(video+'events.c', marker)
src+="""
JNIEXPORT void bindFailure(int error){bindError=error;}
JNIEXPORT void swap(void){Android_GLES_SwapWindow(&device,&win);}
JNIEXPORT void setPaused(int paused){SDL_AtomicSet(&android_paused,paused);if(paused)Android_ClearResumeBudget();}
JNIEXPORT int budgetToken(void){return Android_ResumeBudgetToken();}
JNIEXPORT void tryAdmit(int token){Android_ResumeFrameAdmitted(token);}
JNIEXPORT void pauseGame(void){android_egl_context_backup(&win);}
JNIEXPORT void resumeGame(int error){fail=error;android_egl_context_restore(&win);}
"""
with tempfile.TemporaryDirectory(dir=root/'build') as tmp:
    tmp=Path(tmp)
    (tmp/'test.c').write_text(src)
    inc=(root.parent/'source/build/include/android_surface.inc').read_text()
    gate=inc[inc.index('static void androidSurfaceEvent'):inc.index('// Both game menus')]
    (tmp/'gate.cpp').write_text("""
#define EDUKE_ANDROID_VOIDSW
#define USE_OPENGL
typedef unsigned char Uint8;
enum {SDL_WINDOWEVENT_MINIMIZED, SDL_WINDOWEVENT_FOCUS_LOST,SDL_WINDOWEVENT_FOCUS_GAINED,
      SDL_WINDOWEVENT_MAXIMIZED,SDL_WINDOWEVENT_RESTORED,SDL_WINDOWEVENT_SIZE_CHANGED,SDL_WINDOWEVENT_RESIZED};
int sdl_resize,mobile_halted,sdl_minimized,nogl,androidPresentFrame,mobile_video_reset_pending;
int sdl_context=1,sdl_window=1,appactive=1,xres=1920,yres=1080,viewports,queries;
unsigned androidRestoreSerial;
struct {int width;} gl;
bool androidSurfacePending=true;
unsigned gen=1;
unsigned SDL_AndroidDrawableGeneration(){return gen;}
bool swGLCurrent(){++queries;return true;}
int SDL_GL_GetCurrentContext(){++queries;return 1;}
bool androidDrawSize(int &w,int &h){++queries;w=xres;h=yres;return true;}
void SDL_Delay(int){}
void buildgl_setViewport(int,int,int,int){++viewports;}
""" + gate + """
extern "C" __declspec(dllexport) int gateTest(){
    androidRestoreSurface();
    if(viewports!=1 || !SW_AndroidDrawable())return 1;
    queries=0;
    for(int i=0;i<1000;++i){
        gen=0;
        if(SW_AndroidDrawable())return 2;
        appactive=0;androidSurfaceEvent(SDL_WINDOWEVENT_FOCUS_LOST);
        androidRestoreSurface();
        if(SW_AndroidDrawable())return 3;
        gen=1;appactive=1;androidSurfaceEvent(SDL_WINDOWEVENT_FOCUS_GAINED);
        androidRestoreSurface();
    }
    if(queries || viewports!=1 || mobile_video_reset_pending)return 4;
    mobile_halted=1;androidSurfaceEvent(SDL_WINDOWEVENT_MINIMIZED);gen=2;
    if(SW_AndroidDrawable())return 5;
    mobile_halted=0;androidSurfaceEvent(SDL_WINDOWEVENT_RESTORED);
    if(SW_AndroidDrawable())return 6;
    androidRestoreSurface();androidRestoreSurface();
    if(!SW_AndroidDrawable() || viewports!=2 || mobile_video_reset_pending)return 7;
    return 0;
}
""")
    layer = root.parent/'source/build/src/sdlayer.cpp'
    (tmp/'duke.cpp').write_text("""
#define __ANDROID__
#define USE_OPENGL
#define EDUKE_ANDROID_DUKE_FRAME_GATE
#define LOG_F(...)
#define UNREFERENCED_PARAMETER(value) (void)(value)
namespace duke {
using uint64_t = unsigned long long;
using int32_t = int;
using Uint32 = unsigned;
using Uint8 = unsigned char;
enum {SDL_WINDOWEVENT_MINIMIZED, SDL_WINDOWEVENT_FOCUS_LOST, SDL_WINDOWEVENT_FOCUS_GAINED,
      SDL_WINDOWEVENT_SIZE_CHANGED, SDL_WINDOWEVENT_RESIZED, SDL_APP_TERMINATING, SDL_APP_LOWMEMORY,
      SDL_APP_WILLENTERBACKGROUND, SDL_APP_DIDENTERBACKGROUND, SDL_APP_WILLENTERFOREGROUND,
      SDL_APP_DIDENTERFOREGROUND, SDL_RENDER_DEVICE_RESET, INVALIDATE_ALL};
struct SDL_Event { int type; };
bool androidSurfacePending = true;
struct { int width; } gl;
int sdl_resize, mobile_halted, sdl_minimized, nogl, appactive=1, sdl_window=1, sdl_context=1;
int context=1, frameplace, mobile_video_reset_pending, xres=1920, yres=1080, width=1920;
int bpp=32, androidPresentFrame, androidRestoreSerial, viewports, invalidations, modeSets;
int viewingrange, yxaspect, videomodereset, xdim=1920, ydim=1080, fullscreen, upscalefactor=1;
unsigned generation=1;
uint64_t frameToken=1;
unsigned SDL_AndroidDrawableGeneration() { return generation; }
uint64_t SDL_AndroidDrawableToken() { return frameToken; }
int SDL_GL_GetCurrentContext() { return context; }
int SDL_GL_GetCurrentWindow() { return sdl_window; }
bool androidDrawSize(int &w, int &h) { w=width; h=yres; return true; }
bool AndroidProbeEnabled() { return false; }
void buildgl_setViewport(int,int,int,int) { ++viewports; }
void glFinish() {}
void gltexinvalidatetype(int) { ++invalidations; }
void AndroidPauseGame(int) {}
void AndroidUpdateMobileHalt(int *halted, Uint32 event) { *halted = event == SDL_APP_WILLENTERBACKGROUND; }
void renderSetAspect(int,int) {}
int videoSetGameMode(int,int,int,int,int) { ++modeSets; xres=width; return 0; }
""" + file_body(layer,'int sdlayer_mobilefilter(') + file_body(layer,'static void androidApplyPendingMode()') +
        gate + file_body(layer,'static void androidRecoverVideo()') + """
static void event(int type) { SDL_Event value{type}; sdlayer_mobilefilter(nullptr, &value); }
extern "C" __declspec(dllexport) int dukeTest() {
    androidRecoverVideo();
    if (!AndroidDrawableFrame() || viewports!=1 || modeSets) return 1;
    for (int depth=32; depth>=8; depth-=24) {
        bpp=depth;  // Hardware display path for both Polymer and Classic.
        auto const before=AndroidDrawableFrame();
        frameToken=0; generation=0;
        if (AndroidDrawableFrame()) return 2;
        event(SDL_APP_WILLENTERBACKGROUND);
        event(SDL_APP_DIDENTERBACKGROUND);
        event(SDL_APP_DIDENTERFOREGROUND);
        androidRecoverVideo();
        if (AndroidDrawableFrame() || mobile_video_reset_pending || invalidations || modeSets) return 3;
        generation=1; frameToken=before+(1ULL<<32);
        androidSurfaceEvent(SDL_WINDOWEVENT_FOCUS_GAINED);
        androidRecoverVideo();
        if (AndroidDrawableFrame()!=frameToken || frameToken==before || viewports!=1 || modeSets) return 4;
    }
    bpp=32;
    frameToken=2; generation=2;
    if (AndroidDrawableFrame()) return 5;
    androidRecoverVideo();
    if (AndroidDrawableFrame()!=2 || viewports!=2 || modeSets) return 6;
    width=1600; frameToken=3; generation=3;
    androidRecoverVideo();
    if (AndroidDrawableFrame()!=3 || viewports!=3 || modeSets!=1) return 7;
    generation=0; frameToken=0;
    event(SDL_RENDER_DEVICE_RESET);
    androidRecoverVideo();
    if (!mobile_video_reset_pending || modeSets!=1) return 8;
    generation=3; frameToken=3; context=2;
    if (AndroidDrawableFrame()) return 9;
    androidRecoverVideo();
    androidRecoverVideo();
    if (AndroidDrawableFrame()!=3 || sdl_context!=2 || viewports!=4 || modeSets!=2 || invalidations) return 10;
    event(SDL_APP_LOWMEMORY);
    if (invalidations!=1) return 11;
    return 0;
}
}
""")
    common = ['clang.exe','--target=x86_64-pc-windows-msvc','-ffreestanding','-fno-stack-protector']
    for args in ((*common,'-std=c++17','-c','gate.cpp','-o','gate.obj'),
                 (*common,'-std=c++17','-c','duke.cpp','-o','duke.obj'),
                 (*common,'-c','test.c','-o','test.obj'),
                 ['ld.lld.exe','-flavor','link','/dll','/noentry','/nodefaultlib','test.obj','gate.obj','duke.obj','/out:test.dll']):
        result=subprocess.run([llvm/args[0],*args[1:]],cwd=tmp,capture_output=True,text=True)
        if result.returncode:
            raise RuntimeError(str(analyze(result.stderr+result.stdout))[:600])
    lib=c.CDLL(str(tmp/'test.dll'))
    lock,entered,release,done=Lock(),Event(),Event(),Event()
    creating,replaced=Event(),Event()
    lose_on_lock = [False]
    lose_on_unlock = [0]
    regain_on_unlock = [False]
    history=[]
    @c.CFUNCTYPE(c.c_int,c.c_int)
    def callback(code):
        if code==100:
            lock.acquire()
            if lose_on_lock[0]:
                lose_on_lock[0] = False
                lib.setPaused(1)
        elif code==101:
            lock.release()
            if lose_on_unlock[0]:
                lose_on_unlock[0]-=1
                if not lose_on_unlock[0]:
                    if regain_on_unlock[0]:
                        regain_on_unlock[0] = False
                        lib.nativeFocusChanged(None,0,0)
                        lib.nativeFocusChanged(None,0,1)
                    else:
                        lib.setPaused(1)
        else:
            history.append(code)
            if code==504:
                creating.set()
                replaced.wait(5)
            if code==201:
                entered.set()
                release.wait(5)
        return code-500 if 500<=code<600 else 0
    assert lib.gateTest()==0
    print('PASS VoidSW hidden render gate, no focus-only EGL queries, one same-size replacement viewport')
    duke_result = lib.dukeTest()
    assert duke_result == 0, duke_result
    print('PASS Duke unchanged drawable pause, replacement viewport, size change, context reset before draw and low memory')
    lib.init(callback)
    assert lib.SDL_AndroidResumeFramesRemaining()==0 # cold startup: no transient cap
    def ui():
        lib.nativeFocusChanged(None,0,0)
        for action in (0,2,2,1):
            lib.onNativeTouch(None,0,0,1,action,c.c_float(),c.c_float(),c.c_float())
        for _ in range(2):
            lib.onNativeSurfaceDestroyed(None,0)
            lib.onNativeSurfaceCreated(None,0)
            lib.onNativeSurfaceChanged(None,0)
        lib.nativeFocusChanged(None,0,1)
        done.set()
    render=Thread(target=lib.swap)
    render.start()
    assert entered.wait(2)
    worker=Thread(target=ui)
    worker.start()
    try:
        assert done.wait(2) and render.is_alive()
        assert history==[201,10,0,2,2,1,402,11],history
    finally:
        release.set()
        render.join()
        worker.join()
    lib.swap()
    lib.pauseGame()
    lib.pauseGame()
    lib.resumeGame(1)
    lib.swap()
    lib.resumeGame(0)
    lib.swap()
    assert history[8:]==[600,301,401,503,607,203],history
    generation=lib.SDL_AndroidDrawableGeneration
    token=lib.SDL_AndroidDrawableToken
    token.restype=c.c_uint64
    assert generation()==2
    history.clear()
    for _ in range(1000):
        lib.nativeFocusChanged(None,0,0)
        assert generation()==0
        lib.nativeFocusChanged(None,0,1)
        assert generation()==2
    assert history==[10,11]*1000
    history.clear()
    lose_on_lock[0] = True
    assert generation() == 0
    lib.setPaused(0)
    before = token()
    lose_on_unlock[0] = 2
    regain_on_unlock[0] = True
    lib.swap()
    assert history == [10,11] and generation() == 2 and before != token(), history
    history.clear()
    # Direct Java-published focus/pause eligibility, even before client events.
    lib.nativeFocusChanged(None,0,0)
    lib.swap()
    lib.nativeFocusChanged(None,0,1)
    lib.setPaused(1)
    lib.swap()
    lib.setPaused(0)
    lib.swap()
    assert history == [10,11,203],history
    history.clear()
    lose_on_unlock[0] = 2  # after the surface snapshot, before final EGL submission
    lib.swap()
    assert history == [] and generation()==0,history
    lib.setPaused(0)
    lib.swap()
    assert history == [203],history
    history.clear()
    lib.pauseGame()
    lib.bindFailure(1)
    lib.resumeGame(0)
    assert generation()==0
    lib.bindFailure(0)
    lib.resumeGame(0)
    assert generation()==3 and history==[600,303,503,607],history
    history.clear()
    lib.pauseGame()
    lib.bindFailure(3)
    lib.resumeGame(0)
    lib.resumeGame(0)
    assert history==[600,700] and generation()==3,history
    print('PASS 1000 focus cycles, BAD_SURFACE without context reset, CONTEXT_LOST with one reset')
    lib.bindFailure(0)
    history.clear()
    lib.pauseGame()
    def newSurface():
        lib.onNativeSurfaceDestroyed(None,0)
        lib.onNativeSurfaceCreated(None,0)
        lib.onNativeSurfaceChanged(None,0)
    newSurface()
    render=Thread(target=lib.resumeGame,args=(0,))
    render.start()
    assert creating.wait(2)
    newSurface()
    replaced.set()
    render.join()
    assert generation()==0 and history==[600,303,403,504],history
    lib.resumeGame(0)
    assert history[-4:]==[304,404,505,607] and generation()==4,history
    print('PASS stale surface rejected during concurrent creation; only latest native window bound')
    # Probe is off until explicitly enabled; real helper remains in the test.
    assert lib.getProbeLogs()==0 and lib.getProbeQueries()==0
    lib.setProbeExtension(1)
    lib.nativeSetSwapProbe(None,0,1)
    for _ in range(6): lib.swap()
    assert (lib.getProbeLogs(), lib.getProbeQueries(), lib.getProbeProcs()) == (9,1,3)
    lib.nativeFocusChanged(None,0,1) # duplicate gain must not open another burst
    lib.swap()
    assert lib.getProbeLogs()==9
    lib.nativeFocusChanged(None,0,0); lib.swap(); lib.nativeFocusChanged(None,0,1)
    lib.setProbeExtension(0)
    for _ in range(6): lib.swap()
    assert (lib.getProbeLogs(), lib.getProbeQueries(), lib.getProbeProcs()) == (18,2,3)
    lib.nativeSetSwapProbe(None,0,0)
    lib.swap()
    assert lib.getProbeLogs()==18
    print('PASS bounded post-focus diagnostic probe OFF/ON, duplicate focus and unsupported extension')
    # Only real focus gain arms four actual admissions; stale token cannot
    # spend a frame in another episode, pause and loss discard old budget.
    budget=lib.SDL_AndroidResumeFramesRemaining
    lib.nativeFocusChanged(None,0,0)
    assert budget()==0
    lib.nativeFocusChanged(None,0,1)
    assert budget()==4
    stale=lib.budgetToken()
    lib.nativeFocusChanged(None,0,0)
    lib.nativeFocusChanged(None,0,1)
    lib.tryAdmit(stale)
    assert budget()==4
    for remaining in (3,2,1,0,0):
        lib.swap()
        assert budget()==remaining
    lib.nativeFocusChanged(None,0,1)
    assert budget()==0
    lib.nativeFocusChanged(None,0,0); lib.nativeFocusChanged(None,0,1)
    lib.swap()
    assert budget()==3
    lib.nativePause(None,0)
    assert budget()==0
    lib.nativeResume(None,0)
    assert budget()==0 # resume alone is not a focus gain
    print('PASS four actual resume submissions, stale token, duplicate focus, pause clears budget')
    import _ctypes
    _ctypes.FreeLibrary(lib._handle)
    print('PASS stalled swap + ordered touch/focus, bounded replacement, unbind, failed restore, retry and swap')
