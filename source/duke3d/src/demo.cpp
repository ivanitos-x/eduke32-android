//-------------------------------------------------------------------------
/*
Copyright (C) 2010 EDuke32 developers and contributors

This file is part of EDuke32.

EDuke32 is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License version 2
as published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/
//-------------------------------------------------------------------------

#include "demo.h"
#include "duke3d.h"
#include "input.h"
#include "menus.h"
#include "savegame.h"
#include "screens.h"

#include "vfs.h"
#ifdef __ANDROID__
#include "osdcmds.h"
#include <EGL/egl.h>
#include <jni.h>
#include <SDL_system.h>
#include <SDL_timer.h>
#include <atomic>
#include <vector>

extern bool SDLDrv_PCM_BeginCapture(int &rate, int &channels);
extern void SDLDrv_PCM_Capture(void *pcm, int bytes);
extern void SDLDrv_PCM_EndCapture();

int32_t demoExportRenderer = REND_POLYMER;
int32_t demoExportHeight = 720;
int32_t demoExportFps = 60;
int32_t demoExportAudio = 1;
int32_t demoExportFrame = 0;
int32_t demoExportSeconds = 0;
DemoExportStatus demoExportStatus = DemoExportStatus::Idle;
int demoExportPercent = 0;

namespace {
std::atomic<uint64_t> demoUiState{0};
std::atomic<int> demoUiPause{-1}, demoUiSeek{0}, demoUiPreview{0};
std::atomic<bool> demoExportMenu{false}, demoExportCancel{false};
bool demoExportRequested;

#if DIAGNOSTICS
#define DEMO_EXPORT_TRACE(...) LOG_F(INFO, "DemoExport: " __VA_ARGS__)
#else
#define DEMO_EXPORT_TRACE(...) ((void)0)
#endif

struct DemoExportJni
{
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    jobject activity = nullptr;
    jclass type = nullptr;

    DemoExportJni()
    {
        if (!env || env->PushLocalFrame(8) < 0)
        {
            env = nullptr;
            return;
        }
        activity = static_cast<jobject>(SDL_AndroidGetActivity());
        if (activity)
            type = env->GetObjectClass(activity);
    }

    ~DemoExportJni()
    {
        if (env)
            env->PopLocalFrame(nullptr);
    }

    int progress()
    {
        auto method = type ? env->GetMethodID(type, "demoExportProgress", "()I") : nullptr;
        int result = method ? env->CallIntMethod(activity, method) : -2;
        if (env && env->ExceptionCheck())
        {
#if DIAGNOSTICS
            env->ExceptionDescribe();
#endif
            env->ExceptionClear();
            return -2;
        }
        return result;
    }

    template <typename... Args>
    bool call(char const *name, char const *signature, Args... args)
    {
        auto method = type ? env->GetMethodID(type, name, signature) : nullptr;
        bool const result = method && env->CallBooleanMethod(activity, method, args...);
        if (env && env->ExceptionCheck())
        {
            env->ExceptionDescribe();
            env->ExceptionClear();
            return false;
        }
        return result;
    }
};

struct DemoCaptureTarget
{
    int width = 0, height = 0;
    GLuint framebuffer = 0, color = 0, depthStencil = 0;
    EGLContext context = EGL_NO_CONTEXT;
    std::vector<uint8_t> indexed;

    bool create(int pixelWidth, int pixelHeight, bool hardware)
    {
        width = pixelWidth;
        height = pixelHeight;
        if (!hardware)
        {
            indexed.resize(size_t(width) * height);
            return true;
        }

        context = eglGetCurrentContext();
        if (context == EGL_NO_CONTEXT || !glGenFramebuffersEXT || !glGenRenderbuffersEXT
            || !glFramebufferRenderbufferEXT)
            return false;
        GLint previousFramebuffer = 0, previousRenderbuffer = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &previousFramebuffer);
        glGetIntegerv(GL_RENDERBUFFER_BINDING_EXT, &previousRenderbuffer);
        for (int i = 0; i < 8 && glGetError() != GL_NO_ERROR; ++i) {}

        glGenFramebuffersEXT(1, &framebuffer);
        glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, framebuffer);
        glGenRenderbuffersEXT(1, &color);
        glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, color);
        glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, width, height);
        glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, GL_RENDERBUFFER_EXT, color);
        glGenRenderbuffersEXT(1, &depthStencil);
        glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, depthStencil);
        glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_DEPTH24_STENCIL8, width, height);
        glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER_EXT, depthStencil);
        GLenum const status = glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT);
        GLenum const error = glGetError();
        glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, previousRenderbuffer);
        glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, previousFramebuffer);
        if (framebuffer && color && depthStencil && status == GL_FRAMEBUFFER_COMPLETE_EXT && error == GL_NO_ERROR)
            return true;

        DEMO_EXPORT_TRACE("capture framebuffer %dx%d status=0x%x error=0x%x", width, height,
                          unsigned(status), unsigned(error));
        release();
        return false;
    }

    bool ready() const
    {
        return framebuffer ? eglGetCurrentContext() == context && glIsFramebufferEXT(framebuffer)
                           : !indexed.empty();
    }

    void release()
    {
        if (context != EGL_NO_CONTEXT && eglGetCurrentContext() == context)
        {
            if (framebuffer) glDeleteFramebuffersEXT(1, &framebuffer);
            if (color) glDeleteRenderbuffersEXT(1, &color);
            if (depthStencil) glDeleteRenderbuffersEXT(1, &depthStencil);
        }
        framebuffer = color = depthStencil = 0;
        context = EGL_NO_CONTEXT;
        indexed.clear();
    }
};

struct DemoCaptureView
{
    int const width = xdim, height = ydim, stride = bytesperline;
    int const range = viewingrange, aspect = yxaspect;
    vec2_t const viewMin = windowxy1, viewMax = windowxy2;
    intptr_t const base = frameplace;
    char const offscreen = offscreenrendering;
    bool const hardware;
    GLint parent = 0, viewport[4]{};

    explicit DemoCaptureView(DemoCaptureTarget &target) : hardware(target.framebuffer != 0)
    {
        if (hardware)
        {
            glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &parent);
            glGetIntegerv(GL_VIEWPORT, viewport);
            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, target.framebuffer);
            glPushAttrib(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT | GL_SCISSOR_BIT);
            glDisable(GL_SCISSOR_TEST);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glDepthMask(GL_TRUE);
            glStencilMask(~0u);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
            glPopAttrib();
            glPushAttrib(GL_SCISSOR_BIT);
            glDisable(GL_SCISSOR_TEST);
        }
        else
        {
            frameplace = reinterpret_cast<intptr_t>(target.indexed.data());
        }
        offscreenrendering = 1;
        videoSetCaptureView(target.width, target.height, hardware ? 0 : target.width, true);
        G_UpdateScreenArea();
    }

    ~DemoCaptureView()
    {
        if (hardware)
        {
            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, parent);
            glPopAttrib();
            glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
            buildgl_setViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        }
        offscreenrendering = offscreen;
        frameplace = base;
        videoSetCaptureView(width, height, stride, false);
        videoSetViewableArea(viewMin.x, viewMin.y, viewMax.x, viewMax.y);
        renderSetAspect(range, aspect);
        pub = pus = NUMPAGES;
    }
};

struct DemoExport
{
    int frame = -1, count = 0, rate = 0, channels = 0;
    int renderer = REND_CLASSIC, depth = 0, savedVsync = 0;
    int savedWidth = 0, savedHeight = 0, savedFullscreen = 0, savedScale = 1;
    bool mixer = false, codec = false, videoChanged = false;
    DemoCaptureTarget target;
    std::vector<uint8_t> pixels;
    std::vector<int16_t> pcm;
#if DIAGNOSTICS
    uint64_t renderTicks = 0, readbackTicks = 0, waitTicks = 0, waitStart = 0;
#endif

    bool fail(char const *stage) const
    {
        DEMO_EXPORT_TRACE("failed stage=%s frame=%d of %d renderer=%d target=%d size=%dx%d bpp=%d",
                          stage, frame, count, videoGetRenderMode(), demoExportRenderer, xdim, ydim, bpp);
        return false;
    }

    bool begin()
    {
        int64_t ticks = g_demo_totalCnt - 1;
        if (demoExportSeconds)
            ticks = min(ticks, int64_t(demoExportSeconds) * REALGAMETICSPERSEC);
        if (ticks <= 0 || ticks >= INT32_MAX / TICSPERFRAME)
            return fail("demo duration");
        count = int(ticks * demoExportFps / REALGAMETICSPERSEC);
        renderer = videoGetRenderMode();
        depth = bpp;
        savedVsync = vsync;
        savedWidth = xres;
        savedHeight = yres;
        savedFullscreen = fullscreen;
        savedScale = upscalefactor;
        videoChanged = true;
        frame = 0;
        DEMO_EXPORT_TRACE("start menu=%d frame count=%d fps=%d renderer=%d target=%d audio=%d",
                          g_currentMenu, count, demoExportFps, renderer, demoExportRenderer, demoExportAudio);
        return true;
    }

    bool prepareReplay()
    {
        // G_EnterLevel can restore the configured display mode during DOS demo setup.
        DEMO_EXPORT_TRACE("replay loaded tick=%d renderer=%d bpp=%d", g_demo_cnt, videoGetRenderMode(), bpp);
        int const exportDepth = demoExportRenderer == REND_CLASSIC ? 8 : 32;
        bool const changeDepth = (bpp > 8) != (exportDepth > 8);
        bool const changeRenderer = videoGetRenderMode() != demoExportRenderer;
        if (changeDepth && videoSetGameMode(fullscreen, xres, yres, exportDepth, upscalefactor) < 0)
            return fail("select video mode");
        if (videoGetRenderMode() != demoExportRenderer && videoSetRenderMode(demoExportRenderer) < 0)
            return fail("select renderer");
        if (videoGetRenderMode() != demoExportRenderer || xdim <= 0 || ydim <= 0)
            return fail("validate replay renderer");
        if (changeDepth || changeRenderer)
            onvideomodechange(bpp > 8);
        G_UpdateScreenArea();
        vsync = videoSetVsync(0);
        if (!target.create(demoExportHeight * 16 / 9, demoExportHeight, demoExportRenderer != REND_CLASSIC))
            return fail("create exact-size capture target");

        mixer = SDLDrv_PCM_BeginCapture(rate, channels);
        if (demoExportAudio && (!mixer || rate <= 0 || (channels != 1 && channels != 2)))
            return fail("start audio capture");
        DemoExportJni jni;
        codec = jni.call("beginDemoExport", "(IIIII)Z", demoExportHeight, demoExportFps,
                         demoExportAudio ? rate : 0, demoExportAudio ? channels : 0, count);
        if (!codec)
            return fail("start encoder worker");
        DEMO_EXPORT_TRACE("replay ready renderer=%d drawable=%dx%d capture=%dx%d audio=%dHz/%dch",
                          videoGetRenderMode(), xdim, ydim, target.width, target.height, rate, channels);
        return true;
    }

    bool write()
    {
        if (videoGetRenderMode() != demoExportRenderer || xdim != target.width || ydim != target.height)
            return fail("renderer or capture dimensions changed");
        DemoExportJni jni;
        if (!jni.type)
            return fail("attach game activity");
        pixels.resize(size_t(xdim) * ydim * 4);
#if DIAGNOSTICS
        auto const readStart = timerGetNanoTicks();
#endif
        videoBeginDrawing();
        bool read = false;
        if (demoExportRenderer == REND_CLASSIC && frameplace)
        {
            auto const *source = reinterpret_cast<uint8_t const *>(frameplace);
            for (int y = 0; y < ydim; ++y)
            {
                auto const *row = source + y * bytesperline;
                auto *destination = pixels.data() + size_t(ydim - 1 - y) * xdim * 4;
                for (int x = 0; x < xdim; ++x)
                {
                    auto const &color = curpalettefaded[row[x]];
                    *destination++ = color.r;
                    *destination++ = color.g;
                    *destination++ = color.b;
                    *destination++ = 255;
                }
            }
            read = true;
        }
        else if (demoExportRenderer != REND_CLASSIC)
        {
            GLint bound = 0;
            glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &bound);
            if (GLuint(bound) != target.framebuffer)
            {
                videoEndDrawing();
                return fail("capture framebuffer changed during render");
            }
            // Discard unrelated errors left by world or UI draws before checking readback.
            for (int i = 0; i < 8 && glGetError() != GL_NO_ERROR; ++i) {}
            glReadPixels(0, 0, xdim, ydim, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            GLenum const error = glGetError();
            read = error == GL_NO_ERROR;
            if (!read)
                DEMO_EXPORT_TRACE("glReadPixels error=0x%x frame=%d", unsigned(error), frame);
        }
        videoEndDrawing();
#if DIAGNOSTICS
        readbackTicks += timerGetNanoTicks() - readStart;
#endif
        if (!read)
            return fail("pixel readback");

        jobject samples = nullptr;
        if (rate)
        {
            int const samplesPerFrame = (int64_t(frame + 1) * rate / demoExportFps)
                                     - (int64_t(frame) * rate / demoExportFps);
            pcm.resize(samplesPerFrame * channels);
            SDLDrv_PCM_Capture(pcm.data(), pcm.size() * sizeof(pcm[0]));
            if (demoExportAudio)
            {
                samples = jni.env->NewDirectByteBuffer(pcm.data(), pcm.size() * sizeof(pcm[0]));
                if (!samples)
                    return fail("create audio buffer");
            }
        }
        auto data = jni.env->NewDirectByteBuffer(pixels.data(), pixels.size());
        if (!data || !jni.call("writeDemoFrame", "(Ljava/nio/ByteBuffer;IILjava/nio/ByteBuffer;)Z",
                               data, xdim, ydim, samples))
            return fail("submit frame");
        if (!frame)
            DEMO_EXPORT_TRACE("first frame handed to encoder");
        return true;
    }

    void signal(bool commit)
    {
        if (codec)
        {
            DemoExportJni jni;
            jni.call("endDemoExport", "(Z)Z", jboolean(commit));
        }
    }

    int progress() { return DemoExportJni().progress(); }

    bool acceptsFrame()
    {
        bool const ready = DemoExportJni().call("demoExportAcceptsFrame", "()Z");
#if DIAGNOSTICS
        if (!ready && !waitStart)
            waitStart = timerGetNanoTicks();
        else if (ready && waitStart)
        {
            waitTicks += timerGetNanoTicks() - waitStart;
            waitStart = 0;
        }
#endif
        return ready;
    }

    void end()
    {
#if DIAGNOSTICS
        if (frame >= 0)
        {
            if (waitStart) waitTicks += timerGetNanoTicks() - waitStart;
            double const millis = 1000.0 / timerGetNanoTickRate();
            DEMO_EXPORT_TRACE("timing submitted=%d render_ms=%.1f readback_ms=%.1f encoder_backpressure_ms=%.1f",
                              frame, renderTicks * millis, readbackTicks * millis, waitTicks * millis);
        }
        renderTicks = readbackTicks = waitTicks = waitStart = 0;
#endif
        signal(false);
        codec = false;
        target.release();
        if (mixer)
        {
            FX_StopAllSounds();
            S_StopMusic();
            SDLDrv_PCM_EndCapture();
            mixer = false;
        }
        if (videoChanged)
        {
            if (depth != bpp || savedWidth != xres || savedHeight != yres || savedFullscreen != fullscreen
                || savedScale != upscalefactor)
                if (videoSetGameMode(savedFullscreen, savedWidth, savedHeight, depth, savedScale) < 0)
                    LOG_F(ERROR, "Could not restore demo preview video mode");
            if (videoGetRenderMode() != renderer && videoSetRenderMode(renderer) < 0)
                LOG_F(ERROR, "Could not restore demo preview renderer");
            onvideomodechange(bpp > 8);
            G_UpdateScreenArea();
            vsync = videoSetVsync(savedVsync);
            videoChanged = false;
        }
        frame = -1;
        demoExportCancel = false;
    }

    ~DemoExport() { end(); }
};

static void Demo_DrawRecFrame(int elapsedSeconds, bool exportView = false)
{
    if (!demoExportFrame)
        return;
    palette_t white = {};
    white.r = white.g = white.b = 255;
    white.f = whitecol;
    palette_t red = {};
    red.r = 196;
    red.g = 40;
    red.b = 30;
    red.f = redcol;
    int const width = exportView ? xdim : min(xdim, ydim * 16 / 9);
    int const height = exportView ? ydim : min(ydim, xdim * 9 / 16);
    int const left = ((xdim - width) / 2 + width / 16) * 4096;
    int const right = (xdim - 1) * 4096 - left;
    int const top = ((ydim - height) / 2 + height / 16) * 4096;
    int const bottom = (ydim - 1) * 4096 - top;
    int const arm = (height / 20) * 4096;
    videoBeginDrawing();
    for (int x : { left, right })
        for (int y : { top, bottom })
        {
            drawlinergb(x, y, x + (x == left ? arm : -arm), y, white);
            drawlinergb(x, y, x, y + (y == top ? arm : -arm), white);
        }
    int const radius = max(2, height / 180);
    int const dotX = right - arm * 2;
    int const dotY = top + (height / 13) * 4096;
    for (int y = -radius; y <= radius; ++y)
    {
        int const span = ksqrt(radius * radius - y * y) * 4096;
        drawlinergb(dotX - span, dotY + y * 4096, dotX + span, dotY + y * 4096, red);
    }
    videoEndDrawing();
    int const textX = dotX / 4096 * 320 / xdim + 5;
    int const textY = dotY / 4096 * 200 / ydim;
    gametext_widenumber(textX, textY - 3, "REC");
    char stamp[24];
    Bsnprintf(stamp, sizeof(stamp), "%02d:%02d", elapsedSeconds / 60, elapsedSeconds % 60);
    gametext_widenumber(textX - 6, textY + 8, stamp);
}

struct DemoUiScope {
    ~DemoUiScope()
    {
        demoUiState = 0;
        demoUiPause = -1;
        demoUiSeek = 0;
        demoUiPreview = 0;
        demoExportMenu = false;
        demoExportRequested = false;
        demoExportStatus = DemoExportStatus::Idle;
    }
};

static void Demo_PresentExportMenu()
{
    g_player[myconnectindex].ps->gm |= MODE_MENU;
    if (!engineFPSLimit(true))
        return;
    videoClearScreen(0);
    M_DisplayMenus();
    videoNextPage();
}
}
void Demo_AndroidExportAction()
{
    uint64_t const state = demoUiState.load();
    if (state && state != UINT64_MAX)
        demoExportMenu = true;
}

bool Demo_ExportOwnsGame()
{
    return demoExportStatus == DemoExportStatus::Preparing || demoExportStatus == DemoExportStatus::Rendering ||
           demoExportStatus == DemoExportStatus::Saving;
}
void Demo_CancelExport() { demoExportCancel = true; }
void Demo_RequestExport()
{
    if (!Demo_ExportOwnsGame())
    {
        demoExportRequested = true;
        demoExportStatus = DemoExportStatus::Preparing;
        demoExportPercent = 0;
        demoUiState = UINT64_MAX;
    }
}
bool Demo_AndroidExportCancelled() { return demoExportCancel.load(); }

uint64_t Demo_AndroidState() { return demoUiState.load(); }
void Demo_AndroidPause(bool pause) { if (demoUiState.load()) demoUiPause = pause; }
void Demo_AndroidSeek(int tick)
{
    if (demoUiState.load() && tick > 0)
    {
        demoUiPreview = tick;
        demoUiSeek = tick;
    }
}
void Demo_AndroidPreview(int tick) { demoUiPreview = demoUiState.load() ? tick : 0; }
#endif

char g_firstDemoFile[BMAX_PATH];

buildvfs_FILE g_demo_filePtr{};  // write
buildvfs_kfd g_demo_recFilePtr = buildvfs_kfd_invalid;  // read

int32_t g_demo_cnt;
int32_t g_demo_goalCnt=0;
int32_t g_demo_totalCnt;
int32_t g_demo_paused=0;
int32_t g_demo_rewind=0;
int32_t g_demo_showStats=1;
static int32_t g_demo_soundToggle;

static int32_t demo_hasdiffs, demorec_diffs=1, demorec_difftics = 2*REALGAMETICSPERSEC;
int32_t demoplay_diffs=1;
int32_t demorec_diffs_cvar=1;
int32_t demorec_force_cvar=0;
int32_t demorec_difftics_cvar = 2*REALGAMETICSPERSEC;
int32_t demorec_diffcompress_cvar=1;
int32_t demorec_synccompress_cvar=1;
int32_t demorec_seeds_cvar=1;
int32_t demoplay_showsync=1;

static int32_t demo_synccompress=1, demorec_seeds=1, demo_hasseeds;

static void Demo_RestoreModes(int32_t menu)
{
    if (menu)
        Menu_Open(myconnectindex);
    else
        Menu_Close(myconnectindex);

    g_player[myconnectindex].ps->gm &= ~MODE_GAME;
    g_player[myconnectindex].ps->gm |= MODE_DEMO;
}

void Demo_PrepareWarp(void)
{
    FX_StopAllSounds();
    S_ClearSoundLocks();
}

static void Demo_SetAllClocks(int32_t clocktime)
{
    totalclock = ototalclock = lockclock = clocktime;
}

static bool demoIsDos;

#pragma pack(push, 1)
struct DosDemoHeader
{
    int32_t ticks;
    uint8_t version, episode, level, skill, coop, friendlyFire;
    int16_t players, monstersOff;
    int32_t respawnMonsters, respawnItems, respawnInventory, playerAi;
    char playerNames[16][32];
};
struct DosDemoInput
{
    int8_t yaw, pitch;
    int16_t forward, side;
    uint32_t buttons;
};
#pragma pack(pop)

static bool Demo_OpenDos(int demoNumber, const char *requested = nullptr)
{
    if (!DUKE || numplayers != 1 || (!requested && g_firstDemoFile[0]) || g_scriptNamePtr || g_addonNum)
        return false;

    char name[14];
    Bsnprintf(name, sizeof(name), "demo%d.dmo", demoNumber);
    auto file = kopen4loadfrommod(requested ? requested : name, requested ? g_loadFromGroupOnly : 1);
    if (file == buildvfs_kfd_invalid)
        return false;

    DosDemoHeader header{};
    int32_t autoRun;
    char mapName[128];
    uint8_t aimMode;
    bool const valid = kread(file, &header, sizeof(header)) == sizeof(header)
        && header.version == 117 && B_LITTLE16(header.players) == 1
        && B_LITTLE32(header.ticks) > 0 && B_LITTLE32(header.ticks) <= 3600 * REALGAMETICSPERSEC
        && header.episode < MAXVOLUMES && header.level < MAXLEVELS
        && header.skill > 0 && header.skill <= 4
        && g_mapInfo[header.episode * MAXLEVELS + header.level].filename
        && kread(file, &autoRun, sizeof(autoRun)) == sizeof(autoRun)
        && kread(file, mapName, sizeof(mapName)) == sizeof(mapName) && !mapName[0]
        && kread(file, &aimMode, sizeof(aimMode)) == sizeof(aimMode);
    if (!valid)
    {
        kclose(file);
        return false;
    }

    g_demo_recFilePtr = file;
    demoIsDos = true;
    demo_hasdiffs = demo_synccompress = demo_hasseeds = 0;
    g_demo_totalCnt = B_LITTLE32(header.ticks) + 1;
    g_demo_cnt = 1;
    ud.reccnt = 0;
    ud.m_coop = header.coop != 0;
    ud.m_ffire = header.friendlyFire != 0;
    ud.m_monsters_off = B_LITTLE16(header.monstersOff) != 0;
    ud.m_respawn_monsters = B_LITTLE32(header.respawnMonsters) != 0;
    ud.m_respawn_items = B_LITTLE32(header.respawnItems) != 0;
    ud.m_respawn_inventory = B_LITTLE32(header.respawnInventory) != 0;
    ud.god = ud.cashman = ud.eog = ud.showallmap = 0;
    ud.noclip = ud.scrollmode = ud.overhead_on = 0;
    Demo_SetAllClocks(0);
    G_NewGame(header.episode, header.level, header.skill);
    g_player[myconnectindex].ps->aim_mode = aimMode != 0;
    g_player[myconnectindex].ps->auto_aim = 1;
    LOG_F(INFO, "Playing DOS Duke 3D demo: %s", name);
    return true;
}


static int32_t G_OpenDemoRead(int32_t g_whichDemo) // 0 = mine
{
    demoIsDos = false;
    int32_t i;
    savehead_t saveh;

    char demofn[14];
    const char *demofnptr;

    if (g_whichDemo == 1 && g_firstDemoFile[0])
    {
        demofnptr = g_firstDemoFile;
    }
    else
    {
        Bsprintf(demofn, DEMOFN_FMT, g_whichDemo);
        demofnptr = demofn;
    }

    if (demofnptr == g_firstDemoFile && Bstrlen(demofnptr) >= 4 &&
        !Bstrcasecmp(demofnptr + Bstrlen(demofnptr) - 4, ".dmo"))
    {
        bool const opened = Demo_OpenDos(g_whichDemo, demofnptr);
        if (!opened)
            LOG_F(ERROR, "Missing or incompatible DOS demo: %s", demofnptr);
        return opened;
    }

    g_demo_recFilePtr = kopen4loadfrommod(demofnptr, g_loadFromGroupOnly);
    if (g_demo_recFilePtr == buildvfs_kfd_invalid)
        return Demo_OpenDos(g_whichDemo);

    Bassert(g_whichDemo >= 1);
    i = sv_loadsnapshot(g_demo_recFilePtr, -g_whichDemo, &saveh);
    if (i)
    {
        LOG_F(INFO, "Unable to play demo #%d (code: %d).", g_whichDemo, i);
        kclose(g_demo_recFilePtr); g_demo_recFilePtr = buildvfs_kfd_invalid;
        return 0;
    }

    demo_hasdiffs = saveh.recdiffsp;
    g_demo_totalCnt = saveh.reccnt;
    demo_synccompress = saveh.synccompress;

    demo_hasseeds = demo_synccompress&2;
    demo_synccompress &= 1;

    i = g_demo_totalCnt/REALGAMETICSPERSEC;
    LOG_F(INFO, "Demo #%d duration is %d min %d sec", g_whichDemo, i/60, i%60);

    g_demo_cnt = 1;
    ud.reccnt = 0;

    ud.god = ud.cashman = ud.eog = ud.showallmap = 0;
    ud.noclip = ud.scrollmode = ud.overhead_on = 0; //= ud.pause_on = 0;

    Demo_SetAllClocks(0);

    return 1;
}

#if KRANDDEBUG
extern void krd_enable(int32_t which);
extern int32_t krd_print(const char *filename);
#endif

void G_OpenDemoWrite(void)
{
    char demofn[BMAX_PATH];
    int32_t i, demonum=1;

    if (ud.recstat == 2)
    {
        kclose(g_demo_recFilePtr);
        g_demo_recFilePtr = buildvfs_kfd_invalid;
    }

    if ((g_player[myconnectindex].ps->gm&MODE_GAME) && g_player[myconnectindex].ps->dead_flag)
    {
        Bstrcpy(apStrings[QUOTE_RESERVED4], "CANNOT START DEMO RECORDING WHEN DEAD!");
        P_DoQuote(QUOTE_RESERVED4, g_player[myconnectindex].ps);
        ud.recstat = ud.m_recstat = 0;
        return;
    }
    if (demorec_diffs_cvar && !demorec_force_cvar)
        for (i=1; i<g_scriptSize-2; i++)
        {
            intptr_t w=apScript[i];
            if (VM_DECODE_INST(w)==CON_RESIZEARRAY && VM_DECODE_LINE_NUMBER(w) && apScript[i+1]>=0 && apScript[i+1]<g_gameArrayCount)
            {
                LOG_F(ERROR, "The CON code possibly contains the CON_RESIZEARRAY command. "
                             "Gamearrays that change their size during the game are unsupported by "
                             "the demo recording system. If you are sure that your code doesn't "
                             "contain the CON_RESIZEARRAY command, you can force recording with the "
                             "`demorec_force' cvar. Alternatively, you can disable diff recording "
                             "with the `demorec_diffs' cvar.");
                Bstrcpy(apStrings[QUOTE_RESERVED4], "FAILED TO START DEMO RECORDING. SEE LOG FILE.");
                P_DoQuote(QUOTE_RESERVED4, g_player[myconnectindex].ps);
                ud.recstat = ud.m_recstat = 0;
                return;
            }
        }
    do
    {
        if (demonum == MAXDEMOS)
            return;

        if (G_ModDirSnprintf(demofn, sizeof(demofn), DEMOFN_FMT, demonum))
        {
            LOG_F(ERROR, "Couldn't start demo writing: INTERNAL ERROR: file name too long");
            goto error_wopen_demo;
        }

        demonum++;

        g_demo_filePtr = buildvfs_fopen_read(demofn);
        if (g_demo_filePtr == NULL)
            break;

        MAYBE_FCLOSE_AND_NULL(g_demo_filePtr);
    }
    while (1);

    g_demo_filePtr = buildvfs_fopen_write(demofn);
    if (g_demo_filePtr == NULL)
        return;

    i=sv_saveandmakesnapshot(g_demo_filePtr, nullptr, -1, demorec_diffs_cvar, demorec_diffcompress_cvar,
                             demorec_synccompress_cvar|(demorec_seeds_cvar<<1));
    if (i)
    {
        MAYBE_FCLOSE_AND_NULL(g_demo_filePtr);
error_wopen_demo:
        Bstrcpy(apStrings[QUOTE_RESERVED4], "FAILED STARTING DEMO RECORDING. SEE OSD FOR DETAILS.");
        P_DoQuote(QUOTE_RESERVED4, g_player[myconnectindex].ps);
        ud.recstat = ud.m_recstat = 0;
        return;
    }

    demorec_seeds = demorec_seeds_cvar;
    demorec_diffs = demorec_diffs_cvar;
    demo_synccompress = demorec_synccompress_cvar;
    demorec_difftics = demorec_difftics_cvar;

    Bsprintf(apStrings[QUOTE_RESERVED4], "DEMO %d RECORDING STARTED", demonum-1);
    P_DoQuote(QUOTE_RESERVED4, g_player[myconnectindex].ps);

    ud.reccnt = 0;
    ud.recstat = ud.m_recstat = 1;  //

#if KRANDDEBUG
    krd_enable(1);
#endif
    g_demo_cnt = 1;
}

// demo_profile: < 0: prepare
static int32_t g_demo_playFirstFlag, g_demo_profile, g_demo_stopProfile;
static int32_t g_demo_exitAfter;
void Demo_PlayFirst(int32_t prof, int32_t exitafter)
{
    g_demo_playFirstFlag = 1;
    g_demo_exitAfter = exitafter;
    Bassert(prof >= 0);
    g_demo_profile = -prof;  // prepare
}

void Demo_SetFirst(const char *demostr)
{
    char *tailptr;
    int32_t i = Bstrtol(demostr, &tailptr, 10);

    if (tailptr==demostr+Bstrlen(demostr) && (unsigned)i < MAXDEMOS)  // demo number passed
        Bsprintf(g_firstDemoFile, DEMOFN_FMT, i);
    else if (Bstrlen(demostr) >= 4 && !Bstrcasecmp(demostr + Bstrlen(demostr) - 4, ".dmo"))
        Bstrncpyz(g_firstDemoFile, demostr, sizeof(g_firstDemoFile));
    else  // native demo file name passed
        maybe_append_ext(g_firstDemoFile, sizeof(g_firstDemoFile), demostr, ".edm");
}


static uint8_t g_demo_seedbuf[RECSYNCBUFSIZ];

static void Demo_WriteSync()
{
    int16_t tmpreccnt;

    buildvfs_fwrite("sYnC", 4, 1, g_demo_filePtr);
    tmpreccnt = (int16_t)ud.reccnt;
    buildvfs_fwrite(&tmpreccnt, sizeof(int16_t), 1, g_demo_filePtr);
    if (demorec_seeds)
        buildvfs_fwrite(g_demo_seedbuf, 1, ud.reccnt, g_demo_filePtr);

    if (demo_synccompress)
        dfwrite_LZ4(recsync, sizeof(input_t), ud.reccnt, g_demo_filePtr);
    else //if (demo_synccompress==0)
        buildvfs_fwrite(recsync, sizeof(input_t), ud.reccnt, g_demo_filePtr);

    ud.reccnt = 0;
}

void G_DemoRecord(void)
{
    int16_t i;

    g_demo_cnt++;

    if (demorec_diffs && (g_demo_cnt%demorec_difftics == 1))
    {
        sv_writediff(g_demo_filePtr);
        demorec_difftics = demorec_difftics_cvar;
    }

    if (demorec_seeds)
        g_demo_seedbuf[ud.reccnt] = (uint8_t)(randomseed>>24);

    for (TRAVERSE_CONNECT(i))
    {
        Bmemcpy(&recsync[ud.reccnt], &g_player[i].input, sizeof(input_t));
        ud.reccnt++;
    }

    if (ud.reccnt > RECSYNCBUFSIZ-MAXPLAYERS || (demorec_diffs && (g_demo_cnt%demorec_difftics == 0)))
        Demo_WriteSync();
}

void G_CloseDemoWrite(void)
{
    if (ud.recstat == 1)
    {
        if (ud.reccnt > 0)
            Demo_WriteSync();

        buildvfs_fwrite("EnD!", 4, 1, g_demo_filePtr);

        // lastly, we need to write the number of written recsyncs to the demo file
        if (buildvfs_fseek_abs(g_demo_filePtr, offsetof(savehead_t, reccnt)))
            perror("G_CloseDemoWrite: final fseek");
        else
            buildvfs_fwrite(&g_demo_cnt, sizeof(g_demo_cnt), 1, g_demo_filePtr);

        ud.recstat = ud.m_recstat = 0;
        MAYBE_FCLOSE_AND_NULL(g_demo_filePtr);

        sv_freemem();

        Bstrcpy(apStrings[QUOTE_RESERVED4], "DEMO RECORDING STOPPED");
        P_DoQuote(QUOTE_RESERVED4, g_player[myconnectindex].ps);
    }
#if KRANDDEBUG
    krd_print("krandrec.log");
#endif
}

static int32_t g_whichDemo = 1;

static int32_t Demo_UpdateState(int32_t frominit)
{
    int32_t j = g_player[myconnectindex].ps->gm&MODE_MENU;
    int32_t k = sv_updatestate(frominit);
    //                            tmpdifftime = g_demo_cnt+12;
    Demo_RestoreModes(j);

    if (k)
        LOG_F(ERROR, "sv_updatestate() returned %d.", k);
    return k;
}

static bool Demo_ReadDosInputs()
{
    DosDemoInput input[RECSYNCBUFSIZ];
    int const count = min(g_demo_totalCnt - g_demo_cnt, RECSYNCBUFSIZ);
    if (count <= 0 || kdfread(input, sizeof(input[0]), count, g_demo_recFilePtr) != count)
        return false;
    for (int i = 0; i < count; ++i)
    {
        recsync[i] = {};
        recsync[i].q16avel = F16(input[i].yaw * 2);
        recsync[i].q16horz = F16(input[i].pitch >> 1);
        recsync[i].fvel = B_LITTLE16(input[i].forward);
        recsync[i].svel = B_LITTLE16(input[i].side);
        recsync[i].bits = B_LITTLE32(input[i].buttons);
    }
    ud.reccnt = count;
    return true;
}

#define CORRUPT(code) do { corruptcode=code; goto corrupt; } while(0)

static int32_t Demo_ReadSync(int32_t errcode)
{
    uint16_t si;
    int32_t i;

    if (kread(g_demo_recFilePtr, &si, sizeof(uint16_t)) != sizeof(uint16_t))
        return errcode;

    i = si;
    if (demo_hasseeds)
    {
        if (kread(g_demo_recFilePtr, g_demo_seedbuf, i) != i)
            return errcode;
    }

    if (demo_synccompress)
    {
        if (kdfread_LZ4(recsync, sizeof(input_t), i, g_demo_recFilePtr) != i)
            return errcode+1;
    }
    else
    {
        int32_t bytes = sizeof(input_t)*i;

        if (kread(g_demo_recFilePtr, recsync, bytes) != bytes)
            return errcode+2;
    }

    ud.reccnt = i;
    return 0;
}

////////// DEMO PROFILING (TIMEDEMO MODE) //////////
static struct {
    int32_t numtics, numframes;
    double totalgamems;
    double totalroomsdrawms, totalrestdrawms;
    double starthiticks;
} g_prof;

int32_t Demo_IsProfiling(void)
{
    return (g_demo_profile > 0);
}

static void Demo_StopProfiling(void)
{
    g_demo_stopProfile = 1;
}

static void Demo_GToc(double t)
{
    g_prof.numtics++;
    g_prof.totalgamems += timerGetFractionalTicks()-t;
}

static void Demo_RToc(double t1, double t2)
{
    g_prof.numframes++;
    g_prof.totalroomsdrawms += t2-t1;
    g_prof.totalrestdrawms += timerGetFractionalTicks()-t2;
}

static void Demo_DisplayProfStatus(void)
{
    char buf[64];

    static int32_t lastpercent=-1;
    int32_t percent = (100*g_demo_cnt)/g_demo_totalCnt;

    if (lastpercent == percent)
        return;
    lastpercent = percent;

    videoClearScreen(0);
    Bsnprintf(buf, sizeof(buf), "timing... %d/%d game tics (%d %%)",
              g_demo_cnt, g_demo_totalCnt, percent);
    gametext_center(60, buf);
    videoNextPage();
}

static void Demo_SetupProfile(void)
{
    g_demo_profile *= -1;  // now >0: profile for real

    g_demo_soundToggle = ud.config.SoundToggle;
    ud.config.SoundToggle = 0;  // restored by Demo_FinishProfile()

    Bmemset(&g_prof, 0, sizeof(g_prof));

    g_prof.starthiticks = timerGetFractionalTicks();
}

static void Demo_FinishProfile(void)
{
    if (Demo_IsProfiling())
    {
        int32_t dn=g_whichDemo-1;
        int32_t nt=g_prof.numtics, nf=g_prof.numframes;
        double gms=g_prof.totalgamems;
        double dms1=g_prof.totalroomsdrawms, dms2=g_prof.totalrestdrawms;

        ud.config.SoundToggle = g_demo_soundToggle;

        if (nt > 0)
        {
            LOG_F(INFO, "== demo %d: %d gametics", dn, nt);
            LOG_F(INFO, "== demo %d game times: %.03f ms (%.03f us/gametic)",
                       dn, gms, (gms*1000.0)/nt);
        }

        if (nf > 0)
        {
            LOG_F(INFO, "== demo %d: %d frames (%d frames/gametic)", dn, nf, g_demo_profile-1);
            LOG_F(INFO, "== demo %d drawrooms times: %.03f s (%.03f ms/frame)",
                       dn, dms1/1000.0, dms1/nf);
            LOG_F(INFO, "== demo %d drawrest times: %.03f s (%.03f ms/frame)",
                       dn, dms2/1000.0, dms2/nf);
        }

        {
            double totalprofms = gms+dms1+dms2;
            double totalms = timerGetFractionalTicks()-g_prof.starthiticks;
            if (totalprofms != 0)
                LOG_F(INFO, "== demo %d: non-profiled time overhead: %.02f %%",
                           dn, 100.0*totalms/totalprofms - 100.0);
        }
    }

    g_demo_profile = 0;
    g_demo_stopProfile = 0;
}
////////////////////

int32_t G_PlaybackDemo(void)
{
    int32_t bigi, j, initsyncofs = 0, lastsyncofs = 0, lastsynctic = 0, lastsyncclock = 0;
    int32_t foundemo = 0, corruptcode, outofsync=0;
    static int32_t in_menu = 0;
#ifdef __ANDROID__
    DemoUiScope demoUiScope;
    bool directDemo = false;
    DemoExport exportJob;
    bool reopeningDemo = false;
    bool exportMenuPaused = false;
    int pauseBeforeMenu = 0;
    int previewTick = 1, previewPaused = 0;
    bool exportReturnToMain = false;
    uint32_t exportFinishedAt = 0;
    char directDemoPath[BMAX_PATH]{};
    int restartSeek = 0, restartPaused = 0, seekPreview = 0;
#endif
    //    static int32_t tmpdifftime=0;

    Demo_SetAllClocks(0);

    if (ready2send)
        return 0;

    if (!g_demo_playFirstFlag)
        g_demo_profile = 0;

RECHECK:
#ifdef __ANDROID__
    directDemo = false;
    demoUiState = 0;
    bool const reopening = reopeningDemo;
    reopeningDemo = false;
#endif
    if (g_demo_playFirstFlag)
        g_demo_playFirstFlag = 0;
    else if (g_demo_exitAfter
#ifdef __ANDROID__
             && !reopening
#endif
    )
        G_GameExit();

#if KRANDDEBUG
    if (foundemo)
        krd_print("krandplay.log");
#endif

    in_menu = g_player[myconnectindex].ps->gm&MODE_MENU;

    pub = NUMPAGES;
    pus = NUMPAGES;

    renderFlushPerms();

#ifdef __ANDROID__
    bool const explicitDemo = g_whichDemo == 1 && g_firstDemoFile[0];
#endif
    if (!g_netServer && ud.multimode < 2)
        foundemo = G_OpenDemoRead(g_whichDemo);

#ifdef __ANDROID__
    if (explicitDemo && !foundemo)
    {
        if (exportJob.frame < 0)
            G_GameExit("Cannot play requested demo.");
        exportJob.fail("reopen demo input");
        exportJob.end();
        demoExportStatus = DemoExportStatus::Failed;
        exportFinishedAt = timerGetTicks();
        g_firstDemoFile[0] = 0;
    }
#endif
    if (foundemo == 0)
    {
        ud.recstat = 0;
        g_player[myconnectindex].ps->gm &= ~MODE_DEMO;

        if (g_whichDemo > 1)
        {
            g_whichDemo = 1;
            goto RECHECK;
        }

        fadepal(0,0,0, 0,252,28);
        P_SetGamePalette(g_player[myconnectindex].ps, BASEPAL, 1);    // JBF 20040308
        G_DrawBackground();
        M_DisplayMenus();
        videoNextPage();
        fadepal(0,0,0, 252,0,-28);
        ud.reccnt = 0;
    }
    else
    {
        ud.recstat = 2;

        g_whichDemo++;
        if (g_whichDemo == MAXDEMOS)
            g_whichDemo = 1;

        g_player[myconnectindex].ps->gm &= ~MODE_GAME;
        g_player[myconnectindex].ps->gm |= MODE_DEMO;

        if (demoIsDos && G_EnterLevel(MODE_DEMO))
        {
#ifdef __ANDROID__
            if (exportJob.frame >= 0)
            {
                exportJob.fail("load replay level");
                exportJob.end();
                demoExportStatus = DemoExportStatus::Failed;
                exportFinishedAt = timerGetTicks();
                g_firstDemoFile[0] = 0;
                reopeningDemo = true;
            }
#endif
            kclose(g_demo_recFilePtr);
            g_demo_recFilePtr = buildvfs_kfd_invalid;
            foundemo = 0;
            goto RECHECK;
        }

        // Snapshot demos restore their own music; DOS input recordings do not.
        if (demoIsDos)
            S_PlayLevelMusicOrNothing(ud.volume_number * MAXLEVELS + ud.level_number);

        lastsyncofs = ktell(g_demo_recFilePtr);
        initsyncofs = lastsyncofs;
        lastsynctic = g_demo_cnt;
        lastsyncclock = (int32_t) totalclock;
        outofsync = 0;
#if KRANDDEBUG
        krd_enable(2);
#endif
        if (g_demo_profile < 0)
        {
            Demo_SetupProfile();
        }
    }

#ifdef __ANDROID__
    if (explicitDemo && foundemo)
    {
        directDemo = true;
        Bstrncpyz(directDemoPath, g_firstDemoFile, sizeof(directDemoPath));
        // Subsequent background demos use the normal menu flow.
        g_firstDemoFile[0] = 0;
        Menu_Close(myconnectindex);
        g_demo_goalCnt = restartSeek;
        g_demo_paused = restartPaused;
        restartSeek = restartPaused = 0;
        if (!g_demo_goalCnt && seekPreview)
        {
            demoUiPreview.compare_exchange_strong(seekPreview, 0);
            seekPreview = 0;
        }
        if (g_demo_paused) S_PauseSounds(true);
        LOG_F(INFO, "Explicit demo started without menu");
        if (exportJob.frame >= 0)
        {
            g_demo_goalCnt = g_demo_paused = 0;
            S_PauseSounds(false);
            Menu_Open(myconnectindex);
            if (demoExportCancel.load() || !exportJob.prepareReplay())
            {
                demoExportStatus = demoExportCancel.load() ? DemoExportStatus::Cancelled : DemoExportStatus::Failed;
                exportJob.end();
                exportFinishedAt = timerGetTicks();
                g_demo_goalCnt = previewTick > 1 ? previewTick : 0;
                g_demo_paused = previewPaused;
                S_PauseSounds(g_demo_paused || ud.pause_on);
            }
        }
        else if (exportReturnToMain)
        {
            exportReturnToMain = false;
            Menu_Open(myconnectindex);
            Menu_AnimateChange(MENU_MAIN, MA_None);
        }
    }
    else
#endif
    if (foundemo == 0 || demoIsDos || in_menu || I_CheckAllInput() || numplayers > 1)
    {
        FX_StopAllSounds();
        S_ClearSoundLocks();
        Menu_Open(myconnectindex);
    }

    ready2send = 0;
    bigi = 0;

    I_ClearAllInput();

    if (foundemo)
    {
        int const mapidx = (ud.volume_number * MAXLEVELS) + ud.level_number;
        Bassert((unsigned)mapidx < ARRAY_SIZE(g_mapInfo));
        auto &m = g_mapInfo[mapidx];

        if (G_HaveUserMap())
            OSD_Printf(OSDTEXT_YELLOW "User Map: %s\n", boardfilename);
        else if (FURY)
            OSD_Printf(OSDTEXT_YELLOW "Entering: %s\n", m.name);
        else
            OSD_Printf(OSDTEXT_YELLOW "E%dL%d: %s\n", ud.volume_number + 1, ud.level_number + 1, m.name);
    }

    //    OSD_Printf("ticcnt=%d, total=%d\n", g_demo_cnt, g_demo_totalCnt);
    while (g_demo_cnt < g_demo_totalCnt || foundemo == 0
#ifdef __ANDROID__
           || exportJob.frame >= 0
#endif
    )
    {
        // Main loop here. It also runs when there's no demo to show,
        // so maybe a better name for this function would be
        // G_MainLoopWhenNotInGame()?

#ifdef __ANDROID__
        int seekBudget = 120;
#endif
        // Demo requested from the OSD, its name is in g_firstDemoFile[]
        if (g_demo_playFirstFlag)
        {
            g_demo_playFirstFlag = 0;
            g_whichDemo = 1;  // force g_firstDemoFile[]
            g_demo_paused = 0;
            goto nextdemo_nomenu;
        }

#ifdef __ANDROID__
        if (foundemo && directDemo && exportJob.frame < 0)
        {
            if (exportMenuPaused && !(g_player[myconnectindex].ps->gm & MODE_MENU))
            {
                exportMenuPaused = false;
                g_demo_paused = pauseBeforeMenu;
                S_PauseSounds(g_demo_paused || ud.pause_on);
            }
            if (!Demo_ExportOwnsGame() && timerGetTicks() - exportFinishedAt > 8000)
                demoExportStatus = DemoExportStatus::Idle;
            if (demoExportRequested)
            {
                demoExportRequested = false;
                demoExportStatus = DemoExportStatus::Preparing;
                demoExportPercent = 0;
                demoUiState = UINT64_MAX;
                previewTick = g_demo_cnt;
                previewPaused = exportMenuPaused ? pauseBeforeMenu : g_demo_paused;
                exportMenuPaused = false;
                if (!demoExportCancel.load() && exportJob.begin())
                {
                    restartSeek = restartPaused = 0;
                    FX_StopAllSounds();
                    S_StopMusic();
                    goto reopen_demo;
                }
                demoExportStatus = demoExportCancel.load() ? DemoExportStatus::Cancelled : DemoExportStatus::Failed;
                exportJob.end();
                exportFinishedAt = timerGetTicks();
            }
            if (demoExportMenu.exchange(false) && !(g_player[myconnectindex].ps->gm & MODE_MENU))
            {
                Menu_AnimateChange(MENU_DEMO_EXPORT, MA_None);
                if (g_currentMenu == MENU_DEMO_EXPORT)
                {
                    pauseBeforeMenu = g_demo_paused;
                    exportMenuPaused = true;
                    g_demo_paused = 1;
                    S_PauseSounds(true);
                    Menu_Open(myconnectindex);
                    S_MenuSound();
                }
            }
            const int pause = demoUiPause.exchange(-1);
            if (pause >= 0)
            {
                g_demo_paused = pause;
                S_PauseSounds(g_demo_paused || ud.pause_on);
            }
            const int seek = demoUiSeek.exchange(0);
            if (seek > 0)
            {
                const int target = clamp(seek, 1, g_demo_totalCnt - 1);
                seekPreview = seek;
                if (target == g_demo_cnt)
                {
                    g_demo_goalCnt = 0;
                    demoUiPreview.compare_exchange_strong(seekPreview, 0);
                    seekPreview = 0;
                }
                else
                {
                    Demo_PrepareWarp();
                    if (demoIsDos && target < g_demo_cnt)
                    {
                        restartSeek = target > 1 ? target : 0;
                        restartPaused = g_demo_paused;
                        Bstrncpyz(g_firstDemoFile, directDemoPath, sizeof(g_firstDemoFile));
                        g_whichDemo = 1;
                        goto nextdemo_nomenu;
                    }
                    g_demo_goalCnt = target;
                    g_demo_rewind = target < g_demo_cnt;
                }
            }
        }
#endif
        if (foundemo && (!g_demo_paused || g_demo_goalCnt))
        {
            if (!demoIsDos && g_demo_goalCnt>0 && g_demo_goalCnt < g_demo_cnt)
            {
                // initialize rewind

                int32_t menu = g_player[myconnectindex].ps->gm&MODE_MENU;

                if (g_demo_goalCnt > lastsynctic)
                {
                    // we can use a previous diff
                    if (Demo_UpdateState(0)==0)
                    {
                        g_demo_cnt = lastsynctic;
                        klseek(g_demo_recFilePtr, lastsyncofs, SEEK_SET);
                        ud.reccnt = 0;

                        Demo_SetAllClocks(lastsyncclock);
                    }
                    else CORRUPT(-1);
                }
                else
                {
                    // update to initial state
                    if (Demo_UpdateState(1) == 0)
                    {
                        klseek(g_demo_recFilePtr, initsyncofs, SEEK_SET);
                        g_levelTextTime = 0;

                        g_demo_cnt = 1;
                        ud.reccnt = 0;

                        //                        ud.god = ud.cashman = ud.eog = ud.showallmap = 0;
                        //                        ud.noclip = ud.scrollmode = ud.overhead_on = ud.pause_on = 0;

                        Demo_SetAllClocks(0);
                    }
                    else CORRUPT(0);
                }

                Demo_RestoreModes(menu);
            }

            if (g_demo_stopProfile)
                Demo_FinishProfile();

#ifdef __ANDROID__
            if (exportJob.frame >= 0)
            {
                static_assert(TICRATE == 120 && REALGAMETICSPERSEC == 30, "Unexpected demo clock");
                demoUiState = UINT64_MAX;
                gameHandleEvents();
                int const encoded = exportJob.progress();
                if (encoded == INT32_MAX || encoded <= -2)
                {
                    DEMO_EXPORT_TRACE("worker terminal code=%d submitted=%d of %d", encoded, exportJob.frame, exportJob.count);
                    demoExportStatus = encoded == INT32_MAX ? DemoExportStatus::Saved
                                     : encoded == -3 ? DemoExportStatus::Cancelled : DemoExportStatus::Failed;
                    goto stop_export;
                }
                if (demoExportCancel.load())
                {
                    DEMO_EXPORT_TRACE("cancelled request=%d after %d of %d submitted", int(demoExportCancel.load()),
                                      exportJob.frame, exportJob.count);
                    demoExportStatus = DemoExportStatus::Cancelled;
                    goto stop_export;
                }
                demoExportPercent = max(0, int(int64_t(encoded) * 100 / exportJob.count));
                if (exportJob.frame == exportJob.count)
                    demoExportStatus = DemoExportStatus::Saving;
                else if (encoded >= 0)
                    demoExportStatus = DemoExportStatus::Rendering;

                if (exportJob.frame == exportJob.count || !exportJob.acceptsFrame())
                {
                    Demo_PresentExportMenu();
                    SDL_Delay(1);
                    continue;
                }
                g_player[myconnectindex].ps->gm &= ~MODE_MENU;
                totalclock = TICSPERFRAME + exportJob.frame * (TICRATE / demoExportFps);
            }
#endif
            while (totalclock >= (lockclock+TICSPERFRAME)
                //                   || (ud.reccnt > REALGAMETICSPERSEC*2 && ud.pause_on)
                || (g_demo_goalCnt>0 && g_demo_cnt<g_demo_goalCnt))
            {
#ifdef __ANDROID__
                if (directDemo && g_demo_goalCnt && --seekBudget < 0)
                    break;
#endif
                if (demoIsDos)
                {
                    if (g_demo_cnt >= g_demo_totalCnt)
                        goto nextdemo;
                    if (ud.reccnt == 0)
                    {
                        bigi = 0;
                        if (!Demo_ReadDosInputs())
                            CORRUPT(13);
                    }
                }
                else
                if (ud.reccnt<=0)
                {
                    // Record count reached zero (or <0, corrupted), need
                    // reading another chunk.

                    char tmpbuf[4];

                    if (ud.reccnt<0)
                    {
                        LOG_F(ERROR, "G_PlaybackDemo: ud.reccnt<0!");
                        CORRUPT(1);
                    }

                    bigi = 0;
                    //reread:
                    if (kread(g_demo_recFilePtr, tmpbuf, 4) != 4)
                        CORRUPT(2);

                    if (Bmemcmp(tmpbuf, "sYnC", 4)==0)
                    {
                        int32_t err = Demo_ReadSync(3);
                        if (err)
                            CORRUPT(err);
                    }

                    else if (demo_hasdiffs && Bmemcmp(tmpbuf, "dIfF", 4)==0)
                    {
                        int32_t k = sv_readdiff(g_demo_recFilePtr);

                        if (k)
                        {
                            LOG_F(ERROR, "sv_readdiff() returned %d.", k);
                            CORRUPT(6);
                        }
                        else
                        {
                            lastsyncofs = ktell(g_demo_recFilePtr);
                            lastsynctic = g_demo_cnt;
                            lastsyncclock = (int32_t) totalclock;

                            if (kread(g_demo_recFilePtr, tmpbuf, 4) != 4)
                                CORRUPT(7);
                            if (Bmemcmp(tmpbuf, "sYnC", 4))
                                CORRUPT(8);

                            {
                                int32_t err = Demo_ReadSync(9);
                                if (err)
                                    CORRUPT(err);
                            }

                            if ((g_demo_goalCnt==0 && demoplay_diffs) ||
                                (g_demo_goalCnt>0 && ud.reccnt/ud.multimode >= g_demo_goalCnt-g_demo_cnt))
                            {
                                Demo_UpdateState(0);
                            }
                        }
                    }
                    else if (Bmemcmp(tmpbuf, "EnD!", 4)==0)
                        goto nextdemo;
                    else CORRUPT(12);

                    if (0)
                    {
corrupt:
                        LOG_F(ERROR, "Demo #%d is corrupt (code %d).", g_whichDemo-1, corruptcode);
nextdemo:
#ifdef __ANDROID__
                        if (exportJob.frame >= 0)
                        {
                            exportJob.fail("demo ended before all frames");
                            demoExportStatus = DemoExportStatus::Failed;
                            goto stop_export;
                        }
#endif
                        Menu_Open(myconnectindex);
nextdemo_nomenu:
                        foundemo = 0;
                        ud.reccnt = 0;
                        kclose(g_demo_recFilePtr); g_demo_recFilePtr = buildvfs_kfd_invalid;

                        if (g_demo_goalCnt>0)
                            g_demo_goalCnt=0;

                        if (Demo_IsProfiling())  // don't reset g_demo_profile if it's < 0
                            Demo_FinishProfile();
                        goto RECHECK;
                    }
                }

                if (demo_hasseeds)
                    outofsync = ((uint8_t)(randomseed>>24) != g_demo_seedbuf[bigi]);

                for (TRAVERSE_CONNECT(j))
                {
                    Bmemcpy(&inputfifo[0][j], &recsync[bigi], sizeof(input_t));
                    bigi++;
                    ud.reccnt--;
                }

                g_demo_cnt++;

                if (Demo_IsProfiling())
                {
                    double t = timerGetFractionalTicks();
                    G_DoMoveThings();
                    Demo_GToc(t);
                }
                else if (!g_demo_paused)
                {
                    // assumption that ud.multimode doesn't change in a demo may not be true
                    // sometime in the future                    v v v v v v v v v
                    if (g_demo_goalCnt==0 || !demo_hasdiffs || ud.reccnt/ud.multimode>=g_demo_goalCnt-g_demo_cnt)
                    {
                        G_DoMoveThings();  // increases lockclock by TICSPERFRAME
                    }
                    else
                    {
                        lockclock += TICSPERFRAME;
                    }
                }
                else
                {
                    int32_t k = ud.config.SoundToggle;
                    ud.config.SoundToggle = 0;
                    G_DoMoveThings();
                    ud.config.SoundToggle = k;
                }

                ototalclock += TICSPERFRAME;

                if (g_demo_goalCnt > 0)
                {
                    // if fast-forwarding, we must update totalclock
                    totalclock += TICSPERFRAME;

//                    OSD_Printf("t:%d, l+T:%d; cnt:%d, goal:%d%s", totalclock, (lockclock+TICSPERFRAME),
//                               g_demo_cnt, g_demo_goalCnt, g_demo_cnt>=g_demo_goalCnt?" ":"\n");
                    if (g_demo_cnt>=g_demo_goalCnt)
                    {
                        g_demo_goalCnt = 0;
#ifdef __ANDROID__
                        if (directDemo && seekPreview)
                        {
                            demoUiPreview.compare_exchange_strong(seekPreview, 0);
                            seekPreview = 0;
                            totalclock = lockclock;
                            break;
                        }
#endif
                    }
                }
            }
        }
        else if (foundemo && g_demo_paused)
            totalclock = lockclock;

#ifdef __ANDROID__
        if (exportJob.frame >= 0)
            demoUiState = UINT64_MAX;
        else if (directDemo && foundemo && !(g_player[myconnectindex].ps->gm & MODE_MENU))
            demoUiState = (uint64_t(g_demo_totalCnt) << 32) | (uint64_t(g_demo_cnt) << 1) | bool(g_demo_paused);
        else
            demoUiState = 0;
        // Process events between seek batches, but don't present intermediate world frames.
        if (directDemo && seekPreview && g_demo_goalCnt)
        {
            gameHandleEvents();
            continue;
        }
#endif
        if (Demo_IsProfiling())
            totalclock += TICSPERFRAME;

#ifdef __ANDROID__
        if (exportJob.frame >= 0)
        {
            if (!exportJob.target.ready())
            {
                exportJob.fail("capture target lost during drawable change");
                demoExportStatus = DemoExportStatus::Failed;
                goto stop_export;
            }
            int const ratio = int(totalclock - lockclock) * 65536 / TICSPERFRAME;
            if (!exportJob.frame)
                DEMO_EXPORT_TRACE("first render tick=%d renderer=%d ratio=%d", g_demo_cnt, videoGetRenderMode(), ratio);
            bool written;
            {
#if DIAGNOSTICS
                auto const renderStart = timerGetNanoTicks();
#endif
                DemoCaptureView captureView(exportJob.target);
                videoClearScreen(0);
                G_DrawRooms(screenpeek, ratio);
                G_DisplayRest(ratio, false);
                Demo_DrawRecFrame(exportJob.frame / demoExportFps, true);
#if DIAGNOSTICS
                exportJob.renderTicks += timerGetNanoTicks() - renderStart;
#endif
                written = exportJob.write();
            }
            if (!written)
            {
                demoExportStatus = DemoExportStatus::Failed;
                goto stop_export;
            }
            if (++exportJob.frame == exportJob.count)
                exportJob.signal(true);

            Demo_PresentExportMenu();
            continue;
        }
        if (false)
        {
stop_export:
            exportJob.end();
            exportReturnToMain = true;
            exportFinishedAt = timerGetTicks();
            restartSeek = previewTick > 1 ? previewTick : 0;
            restartPaused = previewPaused;
reopen_demo:
            Bstrncpyz(g_firstDemoFile, directDemoPath, sizeof(g_firstDemoFile));
            g_whichDemo = 1;
            reopeningDemo = true;
            kclose(g_demo_recFilePtr);
            g_demo_recFilePtr = buildvfs_kfd_invalid;
            foundemo = 0;
            Demo_SetAllClocks(0);
            goto RECHECK;
        }
#endif
        if (engineFPSLimit((g_player[myconnectindex].ps->gm & MODE_MENU) == MODE_MENU))
        {
            G_HandleLocalKeys();

            if (foundemo == 0)
            {
                G_DrawBackground();
            }
            else
            {
                // NOTE: currently, no key/mouse events will be seen while
                // demo-profiling because we need 'totalclock' for ourselves.
                // And handleevents() -> sampletimer() would mess that up.

                // Render one frame (potentially many if profiling)
                if (Demo_IsProfiling())
                {
                    int32_t i, num = g_demo_profile-1;

                    Bassert(totalclock-ototalclock==4);

                    for (i=0; i<num; i++)
                    {
                        double t1 = timerGetFractionalTicks(), t2;

                        //                    initprintf("t=%d, o=%d, t-o = %d\n", totalclock,
                        //                               ototalclock, totalclock-ototalclock);

                                            // NOTE: G_DrawRooms() calculates smoothratio inside and
                                            // ignores the function argument, so we set totalclock
                                            // accordingly.
                        j = (i<<16)/num;
                        totalclock = ototalclock + (j>>16);

                        G_DrawRooms(screenpeek, j);

                        t2 = timerGetFractionalTicks();

                        G_DisplayRest(j);

                        Demo_RToc(t1, t2);
                    }

                    totalclock = ototalclock+4;

                    // draw status
                    Demo_DisplayProfStatus();

                    if (handleevents_peekkeys())
                        Demo_StopProfiling();
                }
                else
                {
                    j = calc_smoothratio(g_demo_paused ? lockclock : totalclock, ototalclock, REALGAMETICSPERSEC);
                    G_DrawRooms(screenpeek, j);
                    G_DisplayRest(j);
#ifdef __ANDROID__
                    if (directDemo)
                        Demo_DrawRecFrame((g_demo_cnt - 1) / REALGAMETICSPERSEC);
#endif
                }
//                    totalclocklock = totalclock;

                if (!Demo_IsProfiling() && (g_player[myconnectindex].ps->gm&MODE_MENU) == 0)
                {
                    if (demoplay_showsync && outofsync)
                        gametext_center(100, "OUT OF SYNC");

                    if (g_demo_showStats
#ifdef __ANDROID__
                        || directDemo
#endif
                    )
                    {
    #if 0
                        if (g_demo_cnt<tmpdifftime)
                            gametext_center(100, "DIFF");

                        {
                            char buf[32];
                            Bsprintf(buf, "RC:%4d  TC:%5d", ud.reccnt, g_demo_cnt);
                            gametext_center_number(100, buf);
                        }
    #endif
                        int shownTick = g_demo_cnt;
#ifdef __ANDROID__
                        int const preview = directDemo ? demoUiPreview.load() : 0;
                        if (preview > 0) shownTick = clamp(preview, 1, g_demo_totalCnt);
#endif
                        j=shownTick/REALGAMETICSPERSEC;
                        Bsprintf(buf, "%02d:%02d", j/60, j%60);
                        gametext_widenumber(18, 16, buf);

                        rotatesprite(60<<16, 16<<16, 32768, 0, SLIDEBAR, 0, 0, 2+8+16+1024, 0, 0, (xdim*95)/320, ydim-1);
                        rotatesprite(90<<16, 16<<16, 32768, 0, SLIDEBAR, 0, 0, 2+8+16+1024, (xdim*95)/320, 0, (xdim*125)/320, ydim-1);
                        rotatesprite(120<<16, 16<<16, 32768, 0, SLIDEBAR, 0, 0, 2+8+16+1024, (xdim*125)/320, 0, (xdim*155)/320, ydim-1);
                        rotatesprite(150<<16, 16<<16, 32768, 0, SLIDEBAR, 0, 0, 2+8+16+1024, (xdim*155)/320, 0, xdim-1, ydim-1);

                        j = (182<<16) - (tabledivide32_noinline((120*(g_demo_totalCnt-shownTick))<<4, g_demo_totalCnt)<<12);
                        rotatesprite_fs(j, (16<<16)+(1<<15), 32768, 0, SLIDEBAR+1, 0, 0, 2+8+16+1024);

                        j=(g_demo_totalCnt-shownTick)/REALGAMETICSPERSEC;
                        Bsprintf(buf, "-%02d:%02d%s", j/60, j%60, g_demo_paused ? "   ^15PAUSED" : "");
                        gametext_widenumber(194, 16, buf);
#ifdef __ANDROID__
                        if (directDemo)
                            gametext_widenumber(252, 16, "EXPORT");
#endif
                    }
                }

                if ((g_netServer || ud.multimode > 1) && g_player[myconnectindex].ps->gm)
                    Net_GetPackets();

                if (g_player[myconnectindex].gotvote == 0 && voting != -1 && voting != myconnectindex)
                    gametext_center(60, "Press F1 to Accept, F2 to Decline");
            }

            if ((g_player[myconnectindex].ps->gm&MODE_MENU) && (g_player[myconnectindex].ps->gm&MODE_EOL))
            {
                Demo_FinishProfile();
                videoNextPage();
                goto RECHECK;
            }

            if ((I_EscapeTrigger()||(MOUSE_GetButtons()&M_RIGHTBUTTON)) && (g_player[myconnectindex].ps->gm&MODE_MENU) == 0 && (g_player[myconnectindex].ps->gm&MODE_TYPE) == 0)
            {
                I_EscapeTriggerClear();
                FX_StopAllSounds();
                S_ClearSoundLocks();
                Menu_Open(myconnectindex);
                Menu_Change(MENU_MAIN);
                S_MenuSound();
            }

            if (Demo_IsProfiling())
            {
                // Do nothing: sampletimer() is reached from M_DisplayMenus() ->
                // Net_GetPackets() else.
            }
            else if (g_player[myconnectindex].ps->gm&MODE_TYPE)
            {
                Net_SendMessage();

                if ((g_player[myconnectindex].ps->gm&MODE_TYPE) != MODE_TYPE)
                {
                    g_player[myconnectindex].ps->gm = 0;
                    Menu_Open(myconnectindex);
                }
            }
            else
            {
                if (ud.recstat != 2)
                    M_DisplayMenus();

                if ((g_netServer || ud.multimode > 1)  && !Menu_IsTextInput(m_currentMenu))
                {
                    ControlInfo noshareinfo;
                    CONTROL_GetInput(&noshareinfo);
                    if (BUTTON(gamefunc_SendMessage))
                    {
                        KB_FlushKeyboardQueue();
                        CONTROL_ClearButton(gamefunc_SendMessage);
                        g_player[myconnectindex].ps->gm = MODE_TYPE;
                        typebuf[0] = 0;
                    }
                }
            }

            if (!Demo_IsProfiling())
                G_PrintGameQuotes(screenpeek);

            if (ud.last_camsprite != ud.camerasprite)
                ud.last_camsprite = ud.camerasprite;

            if (VOLUMEONE)
            {
                if (ud.show_help == 0 && (g_player[myconnectindex].ps->gm&MODE_MENU) == 0)
                    rotatesprite_fs((320-50)<<16, 9<<16, 65536L, 0, BETAVERSION, 0, 0, 2+8+16+128);
            }

            videoNextPage();
        }

        // NOTE: We must prevent handleevents() and Net_GetPackets() from
        // updating totalclock when profiling (both via sampletimer()):
        if (!Demo_IsProfiling())
            gameHandleEvents();

        if (g_player[myconnectindex].ps->gm == MODE_GAME)
        {
            // user wants to play a game, quit showing demo!

            if (foundemo)
            {
#if KRANDDEBUG
                krd_print("krandplay.log");
#endif
                kclose(g_demo_recFilePtr); g_demo_recFilePtr = buildvfs_kfd_invalid;
            }

            return 0;
        }
    }

    ud.multimode = numplayers;  // fixes 2 infinite loops after watching demo
    kclose(g_demo_recFilePtr); g_demo_recFilePtr = buildvfs_kfd_invalid;

    Demo_FinishProfile();

    // if we're in the menu, try next demo immediately
    if (g_player[myconnectindex].ps->gm&MODE_MENU)
        goto RECHECK;

#if KRANDDEBUG
    if (foundemo)
        krd_print("krandplay.log");
#endif

    // finished playing a demo and not in menu:
    // return so that e.g. the title can be shown
    return 1;
}
