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

#ifdef SDL_VIDEO_DRIVER_ANDROID

#include "SDL_androidevents.h"
#include "SDL_events.h"
#include "SDL_hints.h"
#include "SDL_androidkeyboard.h"
#include "SDL_androidwindow.h"
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
#include "SDL_androidgl.h"
#include "SDL_timer.h"
#endif
#include "../SDL_sysvideo.h"
#include "../../events/SDL_events_c.h"

/* Can't include sysaudio "../../audio/android/SDL_androidaudio.h"
 * because of THIS redefinition */

#if !defined(SDL_AUDIO_DISABLED) && defined(SDL_AUDIO_DRIVER_ANDROID)
extern void ANDROIDAUDIO_ResumeDevices(void);
extern void ANDROIDAUDIO_PauseDevices(void);
#else
static void ANDROIDAUDIO_ResumeDevices(void) {}
static void ANDROIDAUDIO_PauseDevices(void) {}
#endif

#if !defined(SDL_AUDIO_DISABLED) && defined(SDL_AUDIO_DRIVER_OPENSLES)
extern void openslES_ResumeDevices(void);
extern void openslES_PauseDevices(void);
#else
static void openslES_ResumeDevices(void)
{
}
static void openslES_PauseDevices(void) {}
#endif

#if !defined(SDL_AUDIO_DISABLED) && defined(SDL_AUDIO_DRIVER_AAUDIO)
extern void aaudio_ResumeDevices(void);
extern void aaudio_PauseDevices(void);
SDL_bool aaudio_DetectBrokenPlayState(void);
#else
static void aaudio_ResumeDevices(void)
{
}
static void aaudio_PauseDevices(void) {}
static SDL_bool aaudio_DetectBrokenPlayState(void) { return SDL_FALSE; }
#endif

/* Number of 'type' events in the event queue */
static int SDL_NumberOfEvents(Uint32 type)
{
    return SDL_PeepEvents(NULL, 0, SDL_PEEKEVENT, type, type);
}

#ifdef SDL_VIDEO_OPENGL_EGL
/* EDuke32: only the SDL video thread retires an active EGL/native pair,
   after unbinding. The UI publishes at most one unused replacement. */
static SDL_bool android_replace_surface(SDL_WindowData *data)
{
    SDL_VideoDevice *_this = SDL_GetVideoDevice();
    ANativeWindow *old_window, *replacement;
    EGLSurface old_surface;
    SDL_LockMutex(Android_ActivityMutex);
    if (!data->surface_invalid) {
        SDL_UnlockMutex(Android_ActivityMutex);
        return SDL_TRUE;
    }
    old_surface = data->egl_surface;
    old_window = data->native_window;
    replacement = data->pending_window;
    data->pending_window = NULL;
    data->native_window = replacement;
    data->egl_surface = EGL_NO_SURFACE;
    data->surface_invalid = replacement ? SDL_FALSE : SDL_TRUE;
    SDL_UnlockMutex(Android_ActivityMutex);

    if (old_surface != EGL_NO_SURFACE) SDL_EGL_DestroySurface(_this, old_surface);
    if (old_window) ANativeWindow_release(old_window);
    if (!replacement) return SDL_FALSE;
    data->egl_surface = SDL_EGL_CreateSurface(_this, (NativeWindowType)replacement);
    if (data->egl_surface == EGL_NO_SURFACE) {
        SDL_LockMutex(Android_ActivityMutex);
        if (!data->surface_invalid) {
            data->pending_window = replacement;
            data->native_window = NULL;
            data->surface_invalid = SDL_TRUE;
        }
        SDL_UnlockMutex(Android_ActivityMutex);
        return SDL_FALSE;
    }
    /* A destroy/create can race the driver call. Never bind an obsolete
       generation. Its resources remain owned here for retirement on retry. */
    SDL_LockMutex(Android_ActivityMutex);
    if (data->surface_invalid) {
        SDL_UnlockMutex(Android_ActivityMutex);
        return SDL_FALSE;
    }
    if (++data->drawable_generation == 0) data->drawable_generation = 1;
    SDL_UnlockMutex(Android_ActivityMutex);
    return SDL_TRUE;
}

static void android_egl_context_restore(SDL_Window *window)
{
    if (window) {
        SDL_Event event;
        SDL_WindowData *data = (SDL_WindowData *)window->driverdata;
        SDL_VideoDevice *video = SDL_GetVideoDevice();
        if (!(window->flags & SDL_WINDOW_OPENGL) || !video || !video->egl_data ||
            !data->backup_done || !android_replace_surface(data)) return;
        video->egl_data->android_bind_error = EGL_SUCCESS;
        if (SDL_GL_MakeCurrent(window, (SDL_GLContext)data->egl_context) < 0) {
            EGLint error = video->egl_data->android_bind_error;
            EGLContext replacement;
            if (error != EGL_CONTEXT_LOST && error != EGL_BAD_CONTEXT) {
                /* A stale drawable is not evidence that the GL objects died.
                   Transfer our unbound native reference for one retry. */
                if (error == EGL_BAD_SURFACE || error == EGL_BAD_NATIVE_WINDOW) {
                    SDL_LockMutex(Android_ActivityMutex);
                    if (!data->surface_invalid) {
                        data->pending_window = data->native_window;
                        data->native_window = NULL;
                        data->surface_invalid = SDL_TRUE;
                    }
                    SDL_UnlockMutex(Android_ActivityMutex);
                }
                return;
            }
#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
            Android_PrivateGL4ESContextLoss("EGL context lost on restore");
#endif
            replacement = (EGLContext)SDL_GL_CreateContext(window);
            if (!replacement) return;
            data->egl_context = replacement;
            event.type = SDL_RENDER_DEVICE_RESET;
            SDL_PushEvent(&event);
        }
        data->backup_done = 0;
    }
}

static void android_egl_context_backup(SDL_Window *window);

static void android_retry_context(SDL_VideoData *video)
{
    if (Android_Window && !video->isPaused && !video->isPausing &&
        (Android_Window->flags & SDL_WINDOW_OPENGL) && !SDL_IsVideoContextExternal()) {
        SDL_WindowData *data = (SDL_WindowData *)Android_Window->driverdata;
        SDL_bool replace;
        SDL_LockMutex(Android_ActivityMutex);
        replace = data->surface_invalid && data->pending_window;
        SDL_UnlockMutex(Android_ActivityMutex);
        if ((!replace && !data->backup_done) || SDL_HasEvent(SDL_QUIT) || SDL_SemValue(Android_PauseSem)) return;
        if (replace) android_egl_context_backup(Android_Window);
        if (data->backup_done) android_egl_context_restore(Android_Window);
    }
}

static void android_egl_context_backup(SDL_Window *window)
{
    if (window) {
        /* Keep a copy of the EGL Context so we can try to restore it when we resume */
        SDL_WindowData *data = (SDL_WindowData *)window->driverdata;
        if (!(window->flags & SDL_WINDOW_OPENGL) || data->backup_done) return;
        data->egl_context = SDL_GL_GetCurrentContext();
        /* We need to do this so the EGLSurface can be freed */
        if (SDL_GL_MakeCurrent(window, NULL) == 0) data->backup_done = SDL_TRUE;
    }
}
#endif

/*
 * Android_ResumeSem and Android_PauseSem are signaled from Java_org_libsdl_app_SDLActivity_nativePause and Java_org_libsdl_app_SDLActivity_nativeResume
 * When the pause semaphore is signaled, if Android_PumpEvents_Blocking is used, the event loop will block until the resume signal is emitted.
 *
 * No polling necessary
 */

#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
static void Android_PumpEvents_BlockingOnce(_THIS)
#else
void Android_PumpEvents_Blocking(_THIS)
#endif
{
    SDL_VideoData *videodata = (SDL_VideoData *)_this->driverdata;
#ifdef SDL_VIDEO_OPENGL_EGL
    android_retry_context(videodata);
#endif

    if (videodata->isPaused) {
        SDL_bool isContextExternal = SDL_IsVideoContextExternal();

#ifdef SDL_VIDEO_OPENGL_EGL
        /* Make sure this is the last thing we do before pausing */
        if (!isContextExternal) {
            android_egl_context_backup(Android_Window);
        }
#endif

        ANDROIDAUDIO_PauseDevices();
        openslES_PauseDevices();
        aaudio_PauseDevices();

        if (SDL_SemWait(Android_ResumeSem) == 0) {

            videodata->isPaused = 0;

            /* Android_ResumeSem was signaled */
            SDL_SendAppEvent(SDL_APP_WILLENTERFOREGROUND);
            SDL_SendAppEvent(SDL_APP_DIDENTERFOREGROUND);
            SDL_SendWindowEvent(Android_Window, SDL_WINDOWEVENT_RESTORED, 0, 0);

            ANDROIDAUDIO_ResumeDevices();
            openslES_ResumeDevices();
            aaudio_ResumeDevices();

            /* Restore the GL Context from here, as this operation is thread dependent */
#ifdef SDL_VIDEO_OPENGL_EGL
            if (!isContextExternal && !SDL_HasEvent(SDL_QUIT)) {
                android_egl_context_restore(Android_Window);
            }
#endif

            /* Make sure SW Keyboard is restored when an app becomes foreground */
            Android_RestoreScreenKeyboardOnResume(_this, Android_Window);
        }
    } else {
        if (videodata->isPausing || SDL_SemTryWait(Android_PauseSem) == 0) {

            /* Android_PauseSem was signaled */
            if (videodata->isPausing == 0) {
                SDL_SendWindowEvent(Android_Window, SDL_WINDOWEVENT_MINIMIZED, 0, 0);
                SDL_SendAppEvent(SDL_APP_WILLENTERBACKGROUND);
                SDL_SendAppEvent(SDL_APP_DIDENTERBACKGROUND);
            }

            /* We've been signaled to pause (potentially several times), but before we block ourselves,
             * we need to make sure that the very last event (of the first pause sequence, if several)
             * has reached the app */
            if (SDL_NumberOfEvents(SDL_APP_DIDENTERBACKGROUND) > SDL_SemValue(Android_PauseSem)) {
                videodata->isPausing = 1;
            } else {
                videodata->isPausing = 0;
                videodata->isPaused = 1;
            }
        }
    }

    if (aaudio_DetectBrokenPlayState()) {
        aaudio_PauseDevices();
        aaudio_ResumeDevices();
    }
}

#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
static void Android_PumpEvents_NonBlockingOnce(_THIS)
#else
void Android_PumpEvents_NonBlocking(_THIS)
#endif
{
    SDL_VideoData *videodata = (SDL_VideoData *)_this->driverdata;
    static int backup_context = 0;
#ifdef SDL_VIDEO_OPENGL_EGL
    android_retry_context(videodata);
#endif

    if (videodata->isPaused) {

        SDL_bool isContextExternal = SDL_IsVideoContextExternal();
        if (backup_context) {

#ifdef SDL_VIDEO_OPENGL_EGL
            if (!isContextExternal) {
                android_egl_context_backup(Android_Window);
            }
#endif

            if (videodata->pauseAudio) {
                ANDROIDAUDIO_PauseDevices();
                openslES_PauseDevices();
                aaudio_PauseDevices();
            }

            backup_context = 0;
        }

        if (SDL_SemTryWait(Android_ResumeSem) == 0) {

            videodata->isPaused = 0;

            /* Android_ResumeSem was signaled */
            SDL_SendAppEvent(SDL_APP_WILLENTERFOREGROUND);
            SDL_SendAppEvent(SDL_APP_DIDENTERFOREGROUND);
            SDL_SendWindowEvent(Android_Window, SDL_WINDOWEVENT_RESTORED, 0, 0);

            if (videodata->pauseAudio) {
                ANDROIDAUDIO_ResumeDevices();
                openslES_ResumeDevices();
                aaudio_ResumeDevices();
            }

#ifdef SDL_VIDEO_OPENGL_EGL
            /* Restore the GL Context from here, as this operation is thread dependent */
            if (!isContextExternal && !SDL_HasEvent(SDL_QUIT)) {
                android_egl_context_restore(Android_Window);
            }
#endif

            /* Make sure SW Keyboard is restored when an app becomes foreground */
            Android_RestoreScreenKeyboardOnResume(_this, Android_Window);
        }
    } else {
        if (videodata->isPausing || SDL_SemTryWait(Android_PauseSem) == 0) {

            /* Android_PauseSem was signaled */
            if (videodata->isPausing == 0) {
                SDL_SendWindowEvent(Android_Window, SDL_WINDOWEVENT_MINIMIZED, 0, 0);
                SDL_SendAppEvent(SDL_APP_WILLENTERBACKGROUND);
                SDL_SendAppEvent(SDL_APP_DIDENTERBACKGROUND);
            }

            /* We've been signaled to pause (potentially several times), but before we block ourselves,
             * we need to make sure that the very last event (of the first pause sequence, if several)
             * has reached the app */
            if (SDL_NumberOfEvents(SDL_APP_DIDENTERBACKGROUND) > SDL_SemValue(Android_PauseSem)) {
                videodata->isPausing = 1;
            } else {
                videodata->isPausing = 0;
                videodata->isPaused = 1;
                backup_context = 1;
            }
        }
    }

    if (aaudio_DetectBrokenPlayState()) {
        aaudio_PauseDevices();
        aaudio_ResumeDevices();
    }
}

#ifdef EDUKE_PRIVATE_GL4ES_EXPERIMENT
/* This is a private diagnostic game-process barrier, not a production EGL
   recovery policy. Run only on the SDL video thread, outside ActivityMutex.
   A detached context must never return to any engine GL caller. Reuse the
   existing pump/restore path instead of creating a new context. While paused
   preserve the selected SDL pump's ordinary pause/resume semantics; only
   resumed time counts toward the one-second drawable retry budget. */
static void android_private_gl4es_finish_pump(_THIS, void (*pump_once)(_THIS))
{
    SDL_VideoData *video = (SDL_VideoData *)_this->driverdata;
    Uint64 start = 0;
    SDL_bool tracking = SDL_FALSE;
    while (!Android_PrivateGL4ESContextReady()) {
        if (SDL_HasEvent(SDL_QUIT))
            Android_PrivateGL4ESContextLoss("quit while original EGL context detached");

        /* SDL normally waits for the app to dequeue the background event
           before acknowledging pause. In this particular unbound private
           path, returning to the app to dequeue is unsafe. If resume is
           already signaled, acknowledge the pending pause so the ordinary
           resume branch can append foreground events after the queued
           background events, without consuming either in the barrier. */
        if (video->isPausing && SDL_SemValue(Android_ResumeSem)) {
            video->isPausing = 0;
            video->isPaused = 1;
        }

        if (video->isPaused || video->isPausing || SDL_SemValue(Android_PauseSem)) {
            tracking = SDL_FALSE;
        } else {
            Uint64 now = SDL_GetTicks64();
            if (!tracking) {
                start = now;
                tracking = SDL_TRUE;
            } else if (now - start >= 1000) {
                Android_PrivateGL4ESContextLoss("original EGL drawable did not rebind within 1000ms");
            }
        }
        SDL_Delay(12);
        pump_once(_this);
    }
}

void Android_PumpEvents_Blocking(_THIS)
{
    Android_PumpEvents_BlockingOnce(_this);
    android_private_gl4es_finish_pump(_this, Android_PumpEvents_BlockingOnce);
}

void Android_PumpEvents_NonBlocking(_THIS)
{
    Android_PumpEvents_NonBlockingOnce(_this);
    android_private_gl4es_finish_pump(_this, Android_PumpEvents_NonBlockingOnce);
}
#endif

#endif /* SDL_VIDEO_DRIVER_ANDROID */

/* vi: set ts=4 sw=4 expandtab: */
