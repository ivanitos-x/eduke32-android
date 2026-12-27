#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdarg>
#include <exception>
#include <initializer_list>
#include <cstdlib>
#include <vector>
#include <atomic>
#include <string>
#define EDUKE_PRIVATE_GL4ES_EXPERIMENT 1
#define SDL_VIDEO_DRIVER_ANDROID 1
#define SDL_MAJOR_VERSION 2
#define SDL_VIDEO_OPENGL_EGL 1
#define SDL_VERSION_ATLEAST(a,b,c) 1
#include "SDL_private_gl4es_guard.h"
#include "lease.h"
using Uint64=uint64_t;using Uint32=uint32_t;using SDL_threadID=uint64_t;
using SDL_bool=int;
constexpr int SDL_TRUE=1, SDL_FALSE=0;
#define DECLSPEC
#define SDLCALL
#define _THIS SDL_VideoDevice *_this
using SDL_GLContext=void*;
using EGLContext=void*;
using EGLSurface=void*;
using EGLint=int;
using NativeWindowType=void*;
struct ANativeWindow { int tag; };
struct SDL_WindowData {
    EGLContext egl_context;EGLSurface egl_surface; ANativeWindow *native_window,*pending_window;
    bool surface_invalid,backup_done; Uint32 drawable_generation;
};
struct SDL_Window { int flags;void* driverdata; };
struct EglData{int android_bind_error;};
struct SDL_VideoData{bool isPaused,isPausing,pauseAudio;};
struct SDL_VideoDevice{EglData* egl_data;void* driverdata;};
struct SDL_Event{int type;};
constexpr EGLContext EGL_NO_CONTEXT=nullptr;constexpr EGLSurface EGL_NO_SURFACE=nullptr;
constexpr int EGL_SUCCESS=0x3000,EGL_BAD_SURFACE=0x300d,EGL_BAD_NATIVE_WINDOW=0x300b,EGL_CONTEXT_LOST=0x300e,EGL_BAD_CONTEXT=0x3006;
constexpr int SDL_WINDOW_OPENGL=1,SDL_RENDER_DEVICE_RESET=42,SDL_QUIT=43;
static char contextTag, surfaceTag, displayTag, ownerA,ownerB;
static ANativeWindow nativeA{1},nativeB{2};
static SDL_WindowData data{&contextTag,&surfaceTag,&nativeA,nullptr,false,false,1};
static SDL_Window window{SDL_WINDOW_OPENGL,&data};
static SDL_Window *Android_Window=&window;
static EglData eglData{EGL_SUCCESS};
static SDL_VideoData videoData{};
static SDL_VideoDevice video{&eglData,&videoData};
static int activityLock,guardLock,Android_ActivityMutex,Android_PauseSem,Android_ResumeSem;
static std::vector<int> eventOrder;
static constexpr int SDL_APP_WILLENTERBACKGROUND=50,SDL_APP_DIDENTERBACKGROUND=51,
                     SDL_APP_WILLENTERFOREGROUND=52,SDL_APP_DIDENTERFOREGROUND=53,
                     SDL_WINDOWEVENT_MINIMIZED=54,SDL_WINDOWEVENT_RESTORED=55,
                     SDL_PEEKEVENT=1,SDL_KEYDOWN=60;
static int peeps=0;
static Uint64 fakeTicks=0;
static int delayCalls=0, resumeAfter=-1, recoverAfter=-1, quitAfter=-1;
static std::string lastReason;
static bool blocking=false;
static bool quitPending=false,external=false;
static int bindError=EGL_SUCCESS,creates=0,resets=0,destroys=0,createsSurface=0,driverDeletes=0,driverUnloads=0;
static bool centralHook=true;
static void *currentContext=&contextTag;
static Uint64 currentThread=19;
struct TestProcessEnded {};
static void fake_exit(int code){assert(code==75 && !guardLock && !activityLock);throw TestProcessEnded{};}
#define _exit fake_exit
#define ANDROID_LOG_ERROR 6
static int __android_log_print(int,const char*,const char*,const char* reason){lastReason=reason;return 0;}
static SDL_GLContext SDL_GL_GetCurrentContext(){return currentContext;}
static SDL_threadID SDL_ThreadID(){return currentThread;}
static void SDL_EGL_DeleteContext(SDL_VideoDevice*,SDL_GLContext){assert(!activityLock&&!guardLock);++driverDeletes;}
static void SDL_EGL_UnloadLibrary(SDL_VideoDevice*){assert(!activityLock&&!guardLock);++driverUnloads;}
#define SDL_arraysize(a) (sizeof(a)/sizeof((a)[0]))
#define SDL_snprintf snprintf
static const char *SDL_EGL_GetErrorName(int){return "";}
static int SDL_SetError(const char*,...){return -1;}
#include "SDL_android_private_gl4es.inc"
#include "actual-egl-error.inc"
// Driver mock is deliberately below the actual production gate.
static SDL_VideoDevice *SDL_GetVideoDevice(){return &video;}
static void SDL_LockMutex(int){assert(!activityLock&&!guardLock);activityLock=1;}
static void SDL_UnlockMutex(int){assert(activityLock==1);activityLock=0;}
static void ANativeWindow_release(ANativeWindow*){assert(!activityLock&&!guardLock);}
static void SDL_EGL_DestroySurface(SDL_VideoDevice*,EGLSurface){assert(!activityLock&&!guardLock);++destroys;}
static EGLSurface SDL_EGL_CreateSurface(SDL_VideoDevice*,NativeWindowType){assert(!activityLock&&!guardLock);++createsSurface;return &surfaceTag;}
static SDL_GLContext SDL_GL_CreateContext(SDL_Window*) {
    private_before_create();
    ++creates;
    // Deliberately reuse the same handle; epoch still changes when unarmed.
    currentContext=&contextTag;private_record_created();return currentContext;
}
static int SDL_GL_MakeCurrent(SDL_Window*,SDL_GLContext ctx){
    assert(!activityLock&&!guardLock);private_before_bind(ctx);
    if(ctx && bindError!=EGL_SUCCESS){
        eglData.android_bind_error=bindError;
        return centralHook?SDL_EGL_SetErrorEx("bind","eglMakeCurrent",bindError):-1;
    }
    currentContext=ctx;return 0;
}
static void SDL_PushEvent(SDL_Event* e){if(e->type==SDL_RENDER_DEVICE_RESET)++resets;}
static int SDL_HasEvent(int){return quitPending;}
static int SDL_SemValue(int value){return value;}
static int SDL_SemTryWait(int &value){if(!value)return -1;--value;return 0;}
static int SDL_SemWait(int &value){return SDL_SemTryWait(value);}
static int SDL_NumberOfEvents(int){return 0;}
static void SDL_SendAppEvent(int event){eventOrder.push_back(event);}
static void SDL_SendWindowEvent(SDL_Window*,int event,int,int){eventOrder.push_back(event);}
static void ANDROIDAUDIO_PauseDevices(){}
static void ANDROIDAUDIO_ResumeDevices(){}
static void openslES_PauseDevices(){}
static void openslES_ResumeDevices(){}
static void aaudio_PauseDevices(){}
static void aaudio_ResumeDevices(){}
static bool aaudio_DetectBrokenPlayState(){return false;}
static void Android_RestoreScreenKeyboardOnResume(SDL_VideoDevice*,SDL_Window*){}
static bool SDL_IsVideoContextExternal(){return external;}
static Uint64 SDL_GetTicks64(){return fakeTicks;}
static void SDL_Delay(Uint32 ms){
    assert(!activityLock&&!guardLock&&ms>=10);
    fakeTicks+=ms;++delayCalls;
    if(delayCalls==resumeAfter)Android_ResumeSem=1;
    if(delayCalls==recoverAfter)bindError=EGL_SUCCESS;
    if(delayCalls==quitAfter)quitPending=true;
}
#include "actual-restore.inc"
#include "actual-pumps.inc"
static void SDL_PumpEvents(){if(blocking)Android_PumpEvents_Blocking(&video);else Android_PumpEvents_NonBlocking(&video);}
static int SDL_PeepEvents(void*,int,int,int,int){++peeps;return 0;}
#include "actual-peekkeys.inc"
static void resetCold(){
    private_gl4es_guard=PrivateGLGuard{};
    data={&contextTag,&surfaceTag,&nativeA,nullptr,false,false,1};
    currentContext=nullptr;currentThread=19;
    bindError=EGL_SUCCESS;centralHook=true;quitPending=false;external=false;
    videoData={};creates=resets=destroys=createsSurface=driverDeletes=driverUnloads=0;Android_PauseSem=Android_ResumeSem=0;eventOrder.clear();peeps=0;blocking=false;
    fakeTicks=0;delayCalls=0;resumeAfter=recoverAfter=quitAfter=-1;lastReason.clear();
    SDL_GL_CreateContext(&window);
}
template<class F>static void dies(F f){bool ended=false;try{f();}catch(TestProcessEnded const&){ended=true;}assert(ended);}
static void fake_owner_current(){
    assert(SDL_AndroidPrivateGL4ESArm(SDL_AndroidPrivateGL4ESEpoch())==SDL_TRUE);
}
static bool callbackOn;
static const void *resolved=&ownerA;
static void *resolver(const char*){assert(callbackOn);return const_cast<void*>(resolved);}
static int loader(GetProc p){assert(p("test")==resolved);return 1;}
struct LeasePlatform {
    int starts=0,stops=0,detaches=0;
    Binding current(){return {currentContext,currentContext,currentContext?&displayTag:nullptr,currentThread,SDL_AndroidPrivateGL4ESEpoch()};}
    bool arm(uint64_t e){return SDL_AndroidPrivateGL4ESArm(e)==SDL_TRUE;}
    bool markRetired(uint64_t e){return SDL_AndroidPrivateGL4ESRetire(e)==SDL_TRUE;}
    void start(){assert(!callbackOn);callbackOn=true;++starts;}
    void stop(){assert(callbackOn && currentContext);++stops;}
    void detach(){callbackOn=false;++detaches;}
    GetProc resolve(){return resolver;}
    [[noreturn]] void end(const char*){fake_exit(75);std::abort();}
};

// Exercise the actual private client deferred-invalidation gate; bridge is
// represented by the same tested lease owner/context state.
static bool acquired=true;static char ownerToken;
static Uint32 generation=1;
static int canUseCalls=0;
static Uint32 SDL_AndroidDrawableGeneration(){return generation;}
static bool EDukeGL_CanUse_v2(const void*) {
    ++canUseCalls;
    return PrivateGLCanSubmit(&private_gl4es_guard,currentThread,(uintptr_t)currentContext);
}
#include "actual-invalidation.inc"

int main(){
    // Old normal SDL context recovery, even handle reuse, when guard is unarmed.
    resetCold();auto epoch=SDL_AndroidPrivateGL4ESEpoch();
    android_egl_context_backup(&window);bindError=EGL_CONTEXT_LOST;
    android_egl_context_restore(&window);
    assert(creates==2&&resets==1&&SDL_AndroidPrivateGL4ESEpoch()==epoch+1);
    assert(currentContext==&contextTag);
    // Armed lease permits shade (no backup), same-context pause/resume and a new surface.
    resetCold(); Lease l;LeasePlatform p;
    assert(l.open(p,&ownerA,loader)&&l.canUse(p,&ownerA));
    epoch=SDL_AndroidPrivateGL4ESEpoch();
    assert(!l.open(p,&ownerB,loader)&&!l.canUse(p,&ownerB));
    currentThread=23;assert(!l.open(p,&ownerA,loader)&&!l.close(p,&ownerA));
    dies([&](){private_before_bind(&contextTag);});
    currentThread=19;private_before_submit();
    for(int i=0;i<1000;++i){
        android_retry_context(&videoData); // focus-only: no EGL operation.
        assert(creates==1&&resets==0&&l.canUse(p,&ownerA));
        android_egl_context_backup(&window);
        assert(!l.canUse(p,&ownerA)&&!currentContext);
        // Replaced native surface may be same size, or resize; current EGL
        // context is still the original. Same lease/epoch must survive.
        data.surface_invalid=true;data.pending_window=(i&1)?&nativeA:&nativeB;
        android_egl_context_restore(&window);
        assert(l.canUse(p,&ownerA)&&SDL_AndroidPrivateGL4ESEpoch()==epoch&&creates==1);
    }
    assert(createsSurface==1000&&destroys==1000);
    // BAD_SURFACE/BAD_NATIVE_WINDOW do not retire the lease or create a context.
    for(int error:{EGL_BAD_SURFACE,EGL_BAD_NATIVE_WINDOW}){
        android_egl_context_backup(&window);bindError=error;
        android_egl_context_restore(&window);
        assert(creates==1&&resets==0&&data.backup_done&&data.surface_invalid);
        bindError=EGL_SUCCESS;android_retry_context(&videoData);
        assert(l.canUse(p,&ownerA)&&SDL_AndroidPrivateGL4ESEpoch()==epoch);
    }
    dies([&](){Android_GLES_PrivateDeleteContext(&video,&contextTag);});
    dies([&](){Android_GLES_PrivateUnloadLibrary(&video);});
    assert(!driverDeletes&&!driverUnloads);
    assert(l.close(p,&ownerA)&&p.stops==1&&p.detaches==1&&!callbackOn);
    Android_GLES_PrivateDeleteContext(&video,&contextTag);
    Android_GLES_PrivateUnloadLibrary(&video);
    assert(driverDeletes==1&&driverUnloads==1);
    dies([&](){SDL_GL_CreateContext(&window);});
    assert(!l.open(p,&ownerA,loader)); // terminal even if handle reused
    // Test actual context loss from central EGL error path and explicit restore
    // fallback; no replacement/reset event or driver cleanup occurs.
    for(bool central:{false,true})for(int error:{EGL_CONTEXT_LOST,EGL_BAD_CONTEXT}){
        resetCold();fake_owner_current();centralHook=central;
        android_egl_context_backup(&window);bindError=error;
        dies([&](){android_egl_context_restore(&window);});
        assert(creates==1&&resets==0&&driverDeletes==0&&driverUnloads==0);
    }
    // Swap loss is caught by the same production central EGL error callback.
    resetCold();fake_owner_current();
    dies([&](){SDL_EGL_SetErrorEx("swap","eglSwapBuffers",EGL_CONTEXT_LOST);});
    assert(creates==1&&resets==0&&driverDeletes==0);
    // Generation comparison rejects artificially reused identical handles.
    Binding a{&contextTag,&contextTag,&displayTag,19,1},b=a;b.epoch=2;
    assert(!(a==b));
    // Exercise the *actual* blocking and nonblocking pump functions via the
    // real sdlayer peekkeys wrapper; foreground callbacks precede context bind.
    for(bool useBlocking:{false,true}){
        resetCold();fake_owner_current();blocking=useBlocking;
        epoch=SDL_AndroidPrivateGL4ESEpoch();
        Android_PauseSem=1;
        handleevents_peekkeys();
        assert(videoData.isPaused && eventOrder.size()==3);
        assert((eventOrder==std::vector<int>{SDL_WINDOWEVENT_MINIMIZED,SDL_APP_WILLENTERBACKGROUND,SDL_APP_DIDENTERBACKGROUND}));
        data.surface_invalid=true;data.pending_window=&nativeB;
        Android_ResumeSem=1;
        handleevents_peekkeys();
        assert(currentContext==&contextTag && creates==1 && resets==0 && !videoData.isPaused);
        assert(SDL_AndroidPrivateGL4ESEpoch()==epoch);
        assert((eventOrder==std::vector<int>{SDL_WINDOWEVENT_MINIMIZED,SDL_APP_WILLENTERBACKGROUND,SDL_APP_DIDENTERBACKGROUND,
                SDL_APP_WILLENTERFOREGROUND,SDL_APP_DIDENTERFOREGROUND,SDL_WINDOWEVENT_RESTORED}));
        // Same path with real reported loss ends before peekkeys reads input or
        // returns to engine drawing. Both pump styles honor the central gate.
        resetCold();fake_owner_current();blocking=useBlocking;
        Android_PauseSem=1;handleevents_peekkeys();
        Android_ResumeSem=1;bindError=EGL_CONTEXT_LOST;
        int beforePeep=peeps;
        dies([&](){handleevents_peekkeys();});
        assert(peeps==beforePeep&&creates==1&&resets==0);
    }
    // Same-context delayed foreground rebind succeeds within the bounded
    // budget, through the real event pump and peekkeys wrapper.
    for(bool useBlocking:{false,true}){
        resetCold();fake_owner_current();blocking=useBlocking;
        Android_PauseSem=1;handleevents_peekkeys();
        Android_ResumeSem=1;bindError=EGL_BAD_SURFACE;recoverAfter=3;
        auto epoch=SDL_AndroidPrivateGL4ESEpoch();
        handleevents_peekkeys();
        assert(currentContext==&contextTag&&SDL_AndroidPrivateGL4ESEpoch()==epoch&&creates==1&&resets==0);
        assert(delayCalls==3&&fakeTicks==36&&peeps==2);
        // Unavailable drawable past resume timeout never returns to engine.
        resetCold();fake_owner_current();blocking=useBlocking;
        Android_PauseSem=1;handleevents_peekkeys();
        Android_ResumeSem=1;bindError=EGL_BAD_SURFACE;
        dies([&](){handleevents_peekkeys();});
        assert(fakeTicks>=1000&&fakeTicks<=1012&&delayCalls>=83&&delayCalls<=85);
        assert(lastReason.find("1000ms")!=std::string::npos&&creates==1&&resets==0&&peeps==1);
        // Paused time longer than 1s is not counted toward resumed timeout.
        resetCold();fake_owner_current();blocking=useBlocking;
        Android_PauseSem=1;handleevents_peekkeys();resumeAfter=120;
        handleevents_peekkeys();
        assert(fakeTicks==1440&&currentContext==&contextTag&&creates==1&&resets==0&&peeps==2);
        // Quit on a detached drawable never falls through to stale GL cleanup.
        resetCold();fake_owner_current();blocking=useBlocking;
        Android_PauseSem=1;handleevents_peekkeys();quitAfter=2;
        dies([&](){handleevents_peekkeys();});
        assert(lastReason.find("quit while original")!=std::string::npos&&peeps==1);
    }
    // Wrong-thread access at pump return ends without a driver call.
    resetCold();fake_owner_current();currentThread=23;
    dies([&](){Android_PrivateGL4ESContextReady();});
    assert(lastReason.find("outside private GL4ES")!=std::string::npos);
    // The actual request gate publishes without checking GL from UI.
    resetCold();fake_owner_current();generation=1;canUseCalls=0;
    currentThread=23;AndroidDeferGL4ESInvalidation();
    assert(canUseCalls==0&&privateInvalidatePending.load());
    assert(!AndroidTakeGL4ESInvalidation()&&privateInvalidatePending.load());
    currentThread=19;generation=0;
    int before=canUseCalls;assert(!AndroidTakeGL4ESInvalidation()&&canUseCalls==before&&privateInvalidatePending.load());
    generation=1;currentContext=nullptr;
    assert(!AndroidTakeGL4ESInvalidation()&&privateInvalidatePending.load());
    currentContext=&contextTag;
    assert(AndroidTakeGL4ESInvalidation()&&!AndroidTakeGL4ESInvalidation()&&!privateInvalidatePending.load());
    puts("PASS actual SDL restore/error + both pump styles through peekkeys, 1000 same-context replacements, bad drawable retry, genuine loss before reset, bounded resumed recovery/timeout, paused >1s excluded, detached quit, owner/thread/generation, retirement, deferred invalidation");
}
