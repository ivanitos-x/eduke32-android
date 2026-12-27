/*
 * Test-only private GL4ES process ownership gate. Pure C state transitions
 * shared by the Android SDL glue and deterministic host fixture. No EGL calls.
 */
#ifndef SDL_PRIVATE_GL4ES_GUARD_H
#define SDL_PRIVATE_GL4ES_GUARD_H
#include <stdint.h>
typedef enum { PrivateGL_Cold, PrivateGL_Active, PrivateGL_Retired } PrivateGLPhase;
typedef struct {
    uint64_t epoch;
    uint64_t owner_thread;
    uintptr_t context;
    PrivateGLPhase phase;
} PrivateGLGuard;

static inline int PrivateGLCanCreate(const PrivateGLGuard *g) {
    return g->phase == PrivateGL_Cold;
}
static inline int PrivateGLRecordCreated(PrivateGLGuard *g) {
    if (!PrivateGLCanCreate(g) || g->epoch == UINT64_MAX) return 0;
    ++g->epoch;
    return 1;
}
static inline int PrivateGLArm(PrivateGLGuard *g, uint64_t epoch, uint64_t thread, uintptr_t ctx) {
    if (g->phase != PrivateGL_Cold || !epoch || epoch != g->epoch || !thread || !ctx) return 0;
    g->owner_thread=thread; g->context=ctx; g->phase=PrivateGL_Active;
    return 1;
}
static inline int PrivateGLCanBind(const PrivateGLGuard *g, uint64_t thread, uintptr_t ctx) {
    if (g->phase == PrivateGL_Cold) return 1;
    if (thread != g->owner_thread) return 0;
    if (!ctx) return 1; /* Temporary detach, then original-context rebind. */
    return g->phase == PrivateGL_Active && ctx == g->context;
}
static inline int PrivateGLCanSubmit(const PrivateGLGuard *g, uint64_t thread, uintptr_t ctx) {
    if (g->phase == PrivateGL_Cold) return 1;
    return g->phase == PrivateGL_Active && thread == g->owner_thread && ctx && ctx == g->context;
}
static inline int PrivateGLRetire(PrivateGLGuard *g, uint64_t epoch, uint64_t thread) {
    if (g->phase != PrivateGL_Active || epoch != g->epoch || thread != g->owner_thread) return 0;
    g->phase=PrivateGL_Retired;
    return 1;
}
static inline int PrivateGLCanDestroy(const PrivateGLGuard *g, uint64_t thread) {
    return g->phase == PrivateGL_Cold || (g->phase == PrivateGL_Retired && thread == g->owner_thread);
}
static inline int PrivateGLMustEndOnContextLoss(const PrivateGLGuard *g) {
    return g->phase != PrivateGL_Cold;
}
#endif
