#include "lease.h"
#include "gl4esinit.h"
#include <SDL.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <android/log.h>
#include <unistd.h>
#include "dispatch.h"
extern "C" Uint64 SDL_AndroidPrivateGL4ESEpoch();
extern "C" SDL_bool SDL_AndroidPrivateGL4ESArm(Uint64);
extern "C" SDL_bool SDL_AndroidPrivateGL4ESRetire(Uint64);
namespace {
struct Platform {
    Binding current() {
        return {SDL_GL_GetCurrentContext(),eglGetCurrentContext(),eglGetCurrentDisplay(),SDL_ThreadID(),SDL_AndroidPrivateGL4ESEpoch()};
    }
    bool arm(uint64_t epoch) {return SDL_AndroidPrivateGL4ESArm(epoch)==SDL_TRUE;}
    bool markRetired(uint64_t epoch) {return SDL_AndroidPrivateGL4ESRetire(epoch)==SDL_TRUE;}
    [[noreturn]] void end(const char *reason) {
        __android_log_print(ANDROID_LOG_ERROR,"EDuke32GL4ES","PRIVATE GL4ES: test session ending: %s",reason);
        _exit(75);
    }
    void start() {
        set_getprocaddress(SDL_GL_GetProcAddress);
        set_getmainfbsize([](int *w,int *h) {
            if (auto *win=SDL_GL_GetCurrentWindow()) SDL_GL_GetDrawableSize(win,w,h);
            else *w=*h=0;
        });
        initialize_gl4es();
    }
    GetProc resolve() {return gl4es_GetProcAddress;}
    void stop() {close_gl4es();}
    void detach() {set_getmainfbsize(nullptr);set_getprocaddress(nullptr);}
} platform;
Lease lease;
struct Guard {
    static unsigned char busy;
    bool held=!__atomic_test_and_set(&busy,__ATOMIC_ACQUIRE);
    ~Guard(){ if (held) __atomic_clear(&busy,__ATOMIC_RELEASE); }
};
unsigned char Guard::busy;
}
#define API extern "C" __attribute__((visibility("default")))
API const Dispatch *EDukeGL_Open_v2(const void *id, LoadGlad load) {
    Guard lock;
    if (!lock.held || !lease.open(platform,id,load)) return nullptr;
    return &localDispatch;
}
API bool EDukeGL_Close_v2(const void *id) {
    Guard lock;
    return lock.held && lease.close(platform,id);
}
API bool EDukeGL_CanUse_v2(const void *id) {
    Guard lock;
    return lock.held && lease.canUse(platform,id);
}
