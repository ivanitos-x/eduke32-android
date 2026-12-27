#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
#include "SDL_private_gl4es_guard.h"
#include "SDL_atomic.h"
#include <unistd.h>

/* The test gate is process-local. Never hold this spin lock across a driver
   call, ActivityMutex, or logging. It stays terminal once armed. */
static SDL_SpinLock private_gl4es_lock;
static PrivateGLGuard private_gl4es_guard;

static void private_gl4es_end(const char *reason)
{
    __android_log_print(ANDROID_LOG_ERROR, "EDuke32GL4ES",
                        "PRIVATE GL4ES: test game process ending without GL cleanup: %s", reason);
    _exit(75);
}

DECLSPEC Uint64 SDLCALL SDL_AndroidPrivateGL4ESEpoch(void)
{
    Uint64 result;
    SDL_AtomicLock(&private_gl4es_lock);
    result = private_gl4es_guard.epoch;
    SDL_AtomicUnlock(&private_gl4es_lock);
    return result;
}
DECLSPEC SDL_bool SDLCALL SDL_AndroidPrivateGL4ESArm(Uint64 epoch)
{
    int ok;
    uintptr_t ctx = (uintptr_t)SDL_GL_GetCurrentContext();
    Uint64 thread = SDL_ThreadID();
    SDL_AtomicLock(&private_gl4es_lock);
    ok = PrivateGLArm(&private_gl4es_guard, epoch, thread, ctx);
    SDL_AtomicUnlock(&private_gl4es_lock);
    return ok ? SDL_TRUE : SDL_FALSE;
}
DECLSPEC SDL_bool SDLCALL SDL_AndroidPrivateGL4ESRetire(Uint64 epoch)
{
    int ok;
    Uint64 thread = SDL_ThreadID();
    SDL_AtomicLock(&private_gl4es_lock);
    ok = PrivateGLRetire(&private_gl4es_guard, epoch, thread);
    SDL_AtomicUnlock(&private_gl4es_lock);
    return ok ? SDL_TRUE : SDL_FALSE;
}

void Android_PrivateGL4ESContextLoss(const char *reason)
{
    int end;
    SDL_AtomicLock(&private_gl4es_lock);
    end = PrivateGLMustEndOnContextLoss(&private_gl4es_guard);
    SDL_AtomicUnlock(&private_gl4es_lock);
    if (end) private_gl4es_end(reason);
}

/* Only the owning thread may return from SDL event pumping into GL.
   A NULL current context is a recoverable detached drawable; a different
   non-null context is not. The bounded pump barrier handles the former. */
SDL_bool Android_PrivateGL4ESContextReady(void)
{
    PrivateGLGuard snapshot;
    Uint64 thread = SDL_ThreadID();
    uintptr_t ctx = (uintptr_t)SDL_GL_GetCurrentContext();
    SDL_AtomicLock(&private_gl4es_lock);
    snapshot = private_gl4es_guard;
    SDL_AtomicUnlock(&private_gl4es_lock);
    if (snapshot.phase == PrivateGL_Active) {
        if (thread != snapshot.owner_thread || (ctx && ctx != snapshot.context))
            private_gl4es_end("event pump outside private GL4ES owner/context");
        return ctx == snapshot.context ? SDL_TRUE : SDL_FALSE;
    }
    return SDL_TRUE;
}

static void private_before_create(void)
{
    int ok;
    SDL_AtomicLock(&private_gl4es_lock);
    ok = PrivateGLCanCreate(&private_gl4es_guard);
    SDL_AtomicUnlock(&private_gl4es_lock);
    if (!ok) private_gl4es_end("attempted new EGL context after lease was armed");
}
static void private_record_created(void)
{
    int ok;
    SDL_AtomicLock(&private_gl4es_lock);
    ok = PrivateGLRecordCreated(&private_gl4es_guard);
    SDL_AtomicUnlock(&private_gl4es_lock);
    if (!ok) private_gl4es_end("invalid EGL context epoch");
}
static void private_before_bind(SDL_GLContext ctx)
{
    int ok;
    Uint64 thread = SDL_ThreadID();
    SDL_AtomicLock(&private_gl4es_lock);
    ok = PrivateGLCanBind(&private_gl4es_guard, thread, (uintptr_t)ctx);
    SDL_AtomicUnlock(&private_gl4es_lock);
    if (!ok) private_gl4es_end("EGL bind outside owner/context");
}
static void private_before_submit(void)
{
    int ok;
    Uint64 thread = SDL_ThreadID();
    uintptr_t ctx = (uintptr_t)SDL_GL_GetCurrentContext();
    SDL_AtomicLock(&private_gl4es_lock);
    ok = PrivateGLCanSubmit(&private_gl4es_guard, thread, ctx);
    SDL_AtomicUnlock(&private_gl4es_lock);
    if (!ok) private_gl4es_end("EGL submission outside owner/context");
}
static void private_before_destroy(void)
{
    int ok;
    Uint64 thread = SDL_ThreadID();
    SDL_AtomicLock(&private_gl4es_lock);
    ok = PrivateGLCanDestroy(&private_gl4es_guard, thread);
    SDL_AtomicUnlock(&private_gl4es_lock);
    if (!ok) private_gl4es_end("EGL destruction before private lease retirement or wrong thread");
}

void Android_GLES_PrivateDeleteContext(_THIS, SDL_GLContext context)
{
    private_before_destroy();
    SDL_EGL_DeleteContext(_this, context);
}
void Android_GLES_PrivateUnloadLibrary(_THIS)
{
    private_before_destroy();
    SDL_EGL_UnloadLibrary(_this);
}
#endif
