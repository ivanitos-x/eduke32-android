#pragma once
#include <SDL.h>
#include <atomic>
#include <unistd.h>
#include <android/log.h>
struct Dispatch;
extern "C" const Dispatch *EDukeGL_Open_v2(const void *,int (*)(void *(*)(const char *)));
extern "C" bool EDukeGL_Close_v2(const void *);
extern "C" bool EDukeGL_CanUse_v2(const void *);
extern "C" Uint32 SDL_AndroidDrawableGeneration(void);
extern "C" __attribute__((visibility("hidden"))) void SetPrivateImGuiDispatch(const Dispatch *);
static unsigned char ownerToken;
static bool acquired;
static std::atomic<bool> privateInvalidatePending{false};
[[noreturn]] static void AndroidPrivateGL4ESEnd(const char *reason) {
    __android_log_print(ANDROID_LOG_ERROR,"EDuke32GL4ES","PRIVATE GL4ES: test session ending without GL cleanup: %s",reason);
    _exit(75);
}
static bool AndroidLoadGL4ES(int (*load)(void *(*)(const char *))) {
    auto table=EDukeGL_Open_v2(&ownerToken,load);
    // Do not fall back into another renderer using a retired translator.
    if (!table) AndroidPrivateGL4ESEnd("shared GL4ES lease rejected");
    SetPrivateImGuiDispatch(table);
    acquired=true;
    return true;
}
static void AndroidRequirePrivateGL4ESCleanup() {
    if (acquired && !EDukeGL_CanUse_v2(&ownerToken))
        AndroidPrivateGL4ESEnd("cleanup requested without original owner context");
}
static void AndroidStopGL4ES() {
    if (!acquired) return;
    AndroidRequirePrivateGL4ESCleanup();
    if (!EDukeGL_Close_v2(&ownerToken)) AndroidPrivateGL4ESEnd("shared GL4ES close rejected");
    SetPrivateImGuiDispatch(nullptr);
    acquired=false;
}
static void AndroidDeferGL4ESInvalidation() {
    privateInvalidatePending.store(true);
}
static bool AndroidTakeGL4ESInvalidation() {
    // Deferred callback never calls EGL; consume only on the renderer thread
    // with an available original drawable and lease.
    return acquired && privateInvalidatePending.load() && SDL_AndroidDrawableGeneration()
        && EDukeGL_CanUse_v2(&ownerToken) && privateInvalidatePending.exchange(false);
}
