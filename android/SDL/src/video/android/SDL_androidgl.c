/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/
#include "../../SDL_internal.h"

#if defined(SDL_VIDEO_DRIVER_ANDROID) && defined(SDL_VIDEO_OPENGL_EGL)

/* Android SDL video driver implementation */

#include "SDL_video.h"
#include "SDL_system.h"
#include "SDL_timer.h"
#include "../SDL_egl_c.h"
#include "SDL_androidwindow.h"

#include "SDL_androidvideo.h"
#include "SDL_androidgl.h"
#include "../../core/android/SDL_android.h"

#include <android/log.h>

#include <dlfcn.h>

#include "SDL_android_private_gl4es.inc"

int Android_GLES_MakeCurrent(_THIS, SDL_Window *window, SDL_GLContext context)
{
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
    private_before_bind(context);
#endif
    if (window && context) {
        return SDL_EGL_MakeCurrent(_this, ((SDL_WindowData *)window->driverdata)->egl_surface, context);
    } else {
        return SDL_EGL_MakeCurrent(_this, NULL, NULL);
    }
}

SDL_GLContext Android_GLES_CreateContext(_THIS, SDL_Window *window)
{
    /* EDuke32: surface lifetime belongs to the video thread. Never keep
       the UI input lock across an EGL call, including context recovery. */
    EGLSurface surface;
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
    private_before_create();
#endif
    Android_ActivityMutex_Lock_Running();
    surface = ((SDL_WindowData *)window->driverdata)->egl_surface;
    SDL_UnlockMutex(Android_ActivityMutex);
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
    {
        SDL_GLContext created = SDL_EGL_CreateContext(_this, surface);
        if (created) private_record_created();
        return created;
    }
#else
    return SDL_EGL_CreateContext(_this, surface);
#endif
}

#if defined(EDUKE_DEBUG_FRAME_GRAPH)
#include "SDL_androidframetime.h"

/* Measure only the actual EGL call, not sparse diagnostic logs or pre-submit
   driver hooks. No extra EGL state/query, token mutex, or cap changes. */
static int Android_GraphSwap(_THIS, EGLSurface surface, Uint64 token)
{
    const uint32_t control = Android_FrameGraphControl();
    if (control & 1u) {
        const uint64_t before = Android_FrameGraphClock(0);
        const int result = SDL_EGL_SwapBuffers(_this, surface);
        const uint64_t end = Android_FrameGraphClock(0);
        const uint64_t cpu = Android_FrameGraphClock(1);
        Android_FrameGraphPresented(control, token, result, before, end, cpu);
        return result;
    }
    return SDL_EGL_SwapBuffers(_this, surface);
}
#define ANDROID_GRAPH_TOKEN_PARAM , Uint64 token
#define ANDROID_GRAPH_TOKEN_ARG , token
#define ANDROID_GRAPH_SUBMIT(_this, surface) Android_GraphSwap(_this, surface, token)
#else
#define ANDROID_GRAPH_TOKEN_PARAM
#define ANDROID_GRAPH_TOKEN_ARG
#define ANDROID_GRAPH_SUBMIT(_this, surface) SDL_EGL_SwapBuffers(_this, surface)
#endif

/* Diagnostics-only; executed by Android's single video thread after admission.
   No EGL surface attributes or pacing settings are changed. */
static int Android_ProbeSwap(_THIS, EGLSurface surface, Uint32 generation ANDROID_GRAPH_TOKEN_PARAM)
{
    static Uint32 last_serial, last_generation;
    static unsigned frame;
    const Uint32 serial = Android_SwapProbeSerial();
    Uint64 start;
    int result;
    if (!serial) return ANDROID_GRAPH_SUBMIT(_this, surface);
    if (serial != last_serial || generation != last_generation) {
        last_serial = serial;
        last_generation = generation;
        frame = 0;
    }
    if (frame >= 4) return ANDROID_GRAPH_SUBMIT(_this, surface);
    ++frame;
    start = SDL_GetPerformanceCounter();
    __android_log_print(ANDROID_LOG_INFO, "EDukeSwap",
                        "enter focus=%u gen=%u surface=%p frame=%u counter=%llu",
                        serial, generation, (void *)surface, frame, (unsigned long long)start);
    start = SDL_GetPerformanceCounter();
    result = ANDROID_GRAPH_SUBMIT(_this, surface);
    {
        const Uint64 elapsed = SDL_GetPerformanceCounter() - start;
        const Uint64 freq = SDL_GetPerformanceFrequency();
        __android_log_print(ANDROID_LOG_INFO, "EDukeSwap",
                            "return focus=%u gen=%u frame=%u result=%d elapsed_us=%llu",
                            serial, generation, frame, result,
                            (unsigned long long)(freq ? elapsed * 1000000 / freq : 0));
    }
    if (frame == 1 && result == 0 && SDL_AndroidDrawableGeneration() == generation) {
        /* Capability only: EGL_TIMESTAMPS_ANDROID is not enabled here.
           Do not request timestamp values or wait for any fence. */
        const SDL_bool extension = SDL_EGL_HasExtension(_this, SDL_EGL_DISPLAY_EXTENSION,
                                                     "EGL_ANDROID_get_frame_timestamps");
        const int frame_id = extension && _this->egl_data->eglGetProcAddress && _this->egl_data->eglGetProcAddress("eglGetNextFrameIdANDROID") != NULL;
        const int supported = extension && _this->egl_data->eglGetProcAddress && _this->egl_data->eglGetProcAddress("eglGetFrameTimestampSupportedANDROID") != NULL;
        const int timestamps = extension && _this->egl_data->eglGetProcAddress && _this->egl_data->eglGetProcAddress("eglGetFrameTimestampsANDROID") != NULL;
        __android_log_print(ANDROID_LOG_INFO, "EDukeSwap",
                            "timestamps focus=%u gen=%u extension=%d id_proc=%d supported_proc=%d timestamps_proc=%d (capability only)",
                            serial, generation, extension, frame_id, supported, timestamps);
    }
    return result;
}

int Android_GLES_SwapWindow(_THIS, SDL_Window *window)
{
    SDL_WindowData *data;
    EGLSurface surface;
    int budget;
    const Uint64 token = SDL_AndroidDrawableToken();
    const Uint32 generation = (Uint32)token;
    /* Java may have published focus loss or pause before the corresponding
       window event reached the client. Do not queue another frame then. */
    if (!generation) return 0;
    SDL_LockMutex(Android_ActivityMutex);
    data = (SDL_WindowData *)window->driverdata;
    surface = data && !data->surface_invalid && !data->backup_done &&
              data->drawable_generation == generation ? data->egl_surface : EGL_NO_SURFACE;
    SDL_UnlockMutex(Android_ActivityMutex);
    if (surface == EGL_NO_SURFACE) return 0;
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
    private_before_submit();
#endif
    /* Revalidate after capturing the surface and any private pre-submit hook.
       Never keep the UI mutex across EGL; an already in-flight fence cannot
       be canceled here. */
    budget = Android_ResumeBudgetToken();
    if (SDL_AndroidDrawableToken() != token) return 0;
    Android_ResumeFrameAdmitted(budget);
    return Android_ProbeSwap(_this, surface, generation ANDROID_GRAPH_TOKEN_ARG);
}

int Android_GLES_LoadLibrary(_THIS, const char *path)
{
    return SDL_EGL_LoadLibrary(_this, path, (NativeDisplayType)0, 0);
}

#endif /* SDL_VIDEO_DRIVER_ANDROID */

/* vi: set ts=4 sw=4 expandtab: */
