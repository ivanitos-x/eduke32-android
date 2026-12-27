#include "android_runtime_options.h"
#include "android_tile_inspector.h"
// Shared SDL backends. Only touch GL after the event pump has restored the context.
static bool androidSurfacePending = true; // Include cold start without a resize event.
#ifdef USE_OPENGL
#include <EGL/egl.h>
static int androidPresentFrame;
static unsigned androidRestoreSerial;
static bool androidDrawSize(int &width, int &height)
{
    EGLDisplay display = eglGetCurrentDisplay();
    EGLSurface draw = eglGetCurrentSurface(EGL_DRAW);
    EGLint w = 0, h = 0;
    if (display == EGL_NO_DISPLAY || draw == EGL_NO_SURFACE ||
        !eglQuerySurface(display, draw, EGL_WIDTH, &w) ||
        !eglQuerySurface(display, draw, EGL_HEIGHT, &h) || w <= 0 || h <= 0)
        return false;
    width = w;
    height = h;
    return true;
}
#endif

#ifdef USE_OPENGL
bool androidSameGLMode(int x, int y, int bits, int fs, bool record)
{
    static EGLContext context = EGL_NO_CONTEXT;
    static EGLSurface surface = EGL_NO_SURFACE;
    static unsigned generation;
    auto const current = eglGetCurrentContext();
    auto const draw = eglGetCurrentSurface(EGL_DRAW);
    if (record)
    {
        context = current;
        surface = draw;
        generation = androidRestoreSerial;
        return false;
    }
    if (androidSurfacePending || !sdl_context || SDL_GL_GetCurrentContext() != sdl_context ||
        current == EGL_NO_CONTEXT || current != context || draw != surface ||
        mobile_halted || !appactive || sdl_minimized || generation != androidRestoreSerial)
        return false;
    int width, height;
    if (!androidDrawSize(width,height) || width != xres || height != yres) return false;
    return videoCheckMode(&x,&y,bits,fs,0) >= 0 && x == xres && y == yres;
}
#endif

static void androidTracePresent()
{
#if DIAGNOSTICS
    AndroidTileInspector::endFrame();
#endif
#if defined(USE_OPENGL) && DIAGNOSTICS
    static unsigned lastSerial;
    static uint32_t windowStart;
    static unsigned submitted;
    static bool running;
    if (!AndroidDiagnosticsEnabled() || mobile_halted || !appactive)
    {
        running = false;
        return;
    }
    uint32_t const now = SDL_GetTicks();
    if (!running || lastSerial != androidRestoreSerial)
    {
        running = true;
        lastSerial = androidRestoreSerial;
        windowStart = now;
        submitted = 0;
    }
    else ++submitted;
    if (now - windowStart >= 1000u)
    {
        int const fps = int((submitted * 1000ULL + (now-windowStart)/2) / (now-windowStart));
        AndroidReportDisplay(nogl ? nullptr : glinfo.renderer, int(videoGetRenderMode()),
                             xdim, ydim, fps, int(refreshfreq + .5));
        submitted = 0;
        windowStart = now;
    }
#ifdef POLYMER
    extern void androidFinishLightTrace();
    androidFinishLightTrace();
#endif
    static int cap = INT32_MIN, sync = INT32_MIN;
    static double hz;
    static unsigned serial;
    static Uint64 start;
    static int frames;
    if (mobile_halted || !appactive || !sdl_context || SDL_GL_GetCurrentContext() != sdl_context) return;
    if (serial != androidRestoreSerial || cap != r_maxfps || sync != vsync_renderlayer || hz != refreshfreq)
    {
        serial = androidRestoreSerial;
        cap = r_maxfps; sync = vsync_renderlayer; hz = refreshfreq;
        start = SDL_GetPerformanceCounter();
        frames = 0;
        LOG_F(INFO, "Android display cap=%d Hz=%.2f vsync=%d swap=%d", cap, hz, sync, SDL_GL_GetSwapInterval());
    }
    else if (start && ++frames == 60)
    {
        auto elapsed = SDL_GetPerformanceCounter() - start;
        if (elapsed) LOG_F(INFO, "Android submitted FPS=%.1f frames=%d", frames * double(SDL_GetPerformanceFrequency()) / elapsed, frames);
        start = 0;
    }
    if (!androidPresentFrame || mobile_halted || !appactive || !sdl_context ||
        SDL_GL_GetCurrentContext() != sdl_context) return;
    int const frame = androidPresentFrame++;
    if (frame != 1 && frame != 30) return;
    if (frame == 30) androidPresentFrame = 0;
    int width = 0, height = 0;
    androidDrawSize(width, height);
    GLint rgba[4] = {};
    glGetIntegerv(GL_RED_BITS, rgba);
    glGetIntegerv(GL_GREEN_BITS, rgba+1);
    glGetIntegerv(GL_BLUE_BITS, rgba+2);
    glGetIntegerv(GL_ALPHA_BITS, rgba+3);
    GLint v[4] = {}, s[4] = {};
    glGetIntegerv(GL_VIEWPORT, v);
    glGetIntegerv(GL_SCISSOR_BOX, s);
    LOG_F(INFO, "Android pre-swap restore=%u frame=%d egl=%p %dx%d mode=%dx%d bpp=%d rgba=%d/%d/%d/%d viewport=%d,%d %dx%d scissor=%d %d,%d %dx%d",
          androidRestoreSerial, frame, (void *)eglGetCurrentSurface(EGL_DRAW), width, height,
          xres, yres, bpp, rgba[0], rgba[1], rgba[2], rgba[3], v[0], v[1], v[2], v[3], int(glIsEnabled(GL_SCISSOR_TEST)), s[0], s[1], s[2], s[3]);
#endif
}

static void androidSurfaceEvent(Uint8 event)
{
    switch (event)
    {
        case SDL_WINDOWEVENT_MINIMIZED:
        case SDL_WINDOWEVENT_FOCUS_LOST:
            sdl_resize = {};
            break;
#ifndef EDUKE_ANDROID_DUKE_FRAME_GATE
        case SDL_WINDOWEVENT_RESTORED:
        case SDL_WINDOWEVENT_MAXIMIZED:
#endif
#if !defined(EDUKE_ANDROID_VOIDSW) && !defined(EDUKE_ANDROID_DUKE_FRAME_GATE)
        case SDL_WINDOWEVENT_FOCUS_GAINED:
#endif
        case SDL_WINDOWEVENT_SIZE_CHANGED:
        case SDL_WINDOWEVENT_RESIZED:
            androidSurfacePending = true;
            break;
    }
}

#ifdef EDUKE_ANDROID_VOIDSW
static unsigned swDrawableGeneration;

// Called on the video thread. Java can publish focus loss before SDL has
// delivered its window event. Do not even query EGL on the hidden path.
bool SW_AndroidDrawable()
{
    if (!appactive || mobile_halted || sdl_minimized || !sdl_window) return false;
    unsigned const generation = SDL_AndroidDrawableGeneration();
    return generation && (nogl || (generation == swDrawableGeneration && !androidSurfacePending && swGLCurrent()));
}

void SW_AndroidHiddenIdle() { SDL_Delay(12); }
#elif defined(EDUKE_ANDROID_DUKE_FRAME_GATE)
static unsigned androidDrawableGeneration;

uint64_t AndroidDrawableFrame()
{
    if (!appactive || mobile_halted || sdl_minimized || !sdl_window ||
        androidSurfacePending || mobile_video_reset_pending) return 0;
    uint64_t const token = SDL_AndroidDrawableToken();
    return (unsigned)token == androidDrawableGeneration ? token : 0;
}

#ifdef USE_OPENGL
static void androidFinishFrame(char const *stage, uint64_t token)
{
#if DIAGNOSTICS
    static uint64_t lastToken;
    static unsigned calls;
    if (AndroidProbeEnabled())
    {
        if (lastToken != token) { lastToken = token; calls = 0; }
        if (calls < 8)
        {
            ++calls;
            LOG_F(INFO, "Android finish enter: %s epoch=%u gen=%u surface=%p", stage,
                  unsigned(token >> 32), unsigned(token), (void *)eglGetCurrentSurface(EGL_DRAW));
            auto const start = timerGetNanoTicks();
            glFinish();
            LOG_F(INFO, "Android finish return: %s elapsed_us=%.0f", stage,
                  1e6 * (timerGetNanoTicks() - start) / timerGetNanoTickRate());
            return;
        }
    }
#endif
    glFinish();
}
#endif
#endif

static void androidRestoreSurface()
{
    if (mobile_halted || !appactive || sdl_minimized || !sdl_window) return;
#if defined(EDUKE_ANDROID_VOIDSW) || defined(EDUKE_ANDROID_DUKE_FRAME_GATE)
    unsigned const generation = SDL_AndroidDrawableGeneration();
    if (!generation) return;
#ifdef EDUKE_ANDROID_VOIDSW
    unsigned &restoredGeneration = swDrawableGeneration;
#else
    unsigned &restoredGeneration = androidDrawableGeneration;
#endif
    if (generation != restoredGeneration) androidSurfacePending = true;
#endif
    if (!androidSurfacePending) return;
#ifdef USE_OPENGL
    if (!nogl)
    {
        if (!sdl_context || SDL_GL_GetCurrentContext() != sdl_context)
            return;
        int width = 0, height = 0;
#if DIAGNOSTICS
        if (AndroidDiagnosticsEnabled()) SDL_GL_GetDrawableSize(sdl_window, &width, &height);
        int const sdlWidth = width, sdlHeight = height;
#endif
        if (!androidDrawSize(width, height) || width < height)
            return;
#if defined(EDUKE_ANDROID_VOIDSW) || defined(EDUKE_ANDROID_DUKE_FRAME_GATE)
        // Same-size replacement only needs viewport repair. Keep actual
        // mode changes on the normal reset path.
        if (restoredGeneration && (width != xres || height != yres))
            mobile_video_reset_pending = 1;
#endif
        // EGL can replace a drawable without changing its dimensions.
        ++androidRestoreSerial;
        androidPresentFrame = 1;
        gl.width = 0;
        buildgl_setViewport(0, 0, width, height);
#if DIAGNOSTICS
#ifdef EDUKE_ANDROID_DUKE_FRAME_GATE
        if (AndroidDiagnosticsEnabled()) LOG_F(INFO, "Android surface restored: serial=%u gen=%u surface=%p SDL=%dx%d EGL=%dx%d mode=%dx%d depth=%d modeReset=%d", androidRestoreSerial, generation, (void *)eglGetCurrentSurface(EGL_DRAW), sdlWidth, sdlHeight, width, height, xres, yres, bpp, mobile_video_reset_pending);
#else
        if (AndroidDiagnosticsEnabled()) LOG_F(INFO, "Android surface restored: serial=%u SDL=%dx%d EGL=%dx%d mode=%dx%d depth=%d", androidRestoreSerial, sdlWidth, sdlHeight, width, height, xres, yres, bpp);
#endif
#endif
    }
#endif
#if defined(EDUKE_ANDROID_VOIDSW) || defined(EDUKE_ANDROID_DUKE_FRAME_GATE)
    restoredGeneration = generation;
#endif
    androidSurfacePending = false;
}


// Both game menus draw RS_AUTO sprites in full-screen coordinates. The 3D
// pass can have used a smaller viewport, or changed GL without Build's cache.
void androidBeginMenu2D()
{
#ifdef USE_OPENGL
    if (nogl || bpp <= 8 || !sdl_context || SDL_GL_GetCurrentContext() != sdl_context) return;
    polymostSet2dView();
    gl.width = 0;
    buildgl_setViewport(0, 0, xdim, ydim);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
#endif
}
