//-------------------------------------------------------------------------
/*
Copyright (C) 2015 EDuke32 developers and contributors
Copyright (C) 2015 Voidpoint, LLC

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

#include <cmath>
#include "compat.h"
#include "sdl_inc.h"
#include "baselayer.h"
#include "keys.h"
#include "duke3d.h"
#include "common_game.h"
#include "osd.h"
#include "player.h"
#include "game.h"
#include "build.h"
#include "anim.h"
#include "player.h"

#include "keyboard.h"
#include "control.h"
#include "_control.h"

#include "menus.h"

#ifdef __cplusplus
extern "C" {
#endif
extern int SDL_SendKeyboardKey(Uint8 state, SDL_Scancode scancode);
extern int SDL_SendKeyboardText(const char *text);
extern int SDL_SendMouseMotion(SDL_Window * window, Uint32 mouseID, int relative, int x, int y);
extern int SDL_SendMouseButton(SDL_Window * window, Uint32 mouseID, Uint8 state, Uint8 button);

#ifdef __cplusplus
}
#endif

#include "in_android.h"
#include <android/log.h>
#include <atomic>

#if defined __GNUC__
# pragma GCC diagnostic push
# pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

#define LOGI(...) ((void)__android_log_print(ANDROID_LOG_INFO,"DUKE", __VA_ARGS__))

static char sdl_text[2];

droidinput_t droidinput;

// The Android UI and the SDL game loop run on different threads. A release
// must not race with polling or get overwritten by another button's update.
static std::atomic<uint64_t> androidHeldButtons { 0 };
static std::atomic<uint64_t> androidStickyButtons { 0 };
static std::atomic<int> androidPublishedTouchMode { TOUCH_SCREEN_BLANK_TAP };
static std::atomic<double> lookYawJoystickTarget { 0.0 }, lookPitchJoystickTarget { 0.0 };
static std::atomic<double> androidPendingYaw { 0.0 }, androidPendingPitch { 0.0 };
static std::atomic<double> androidPendingMapZoom { 0.0 };
static std::atomic<double> androidPendingMapX { 0.0 }, androidPendingMapY { 0.0 };
static std::atomic<double> androidPendingMapRotation { 0.0 };
static std::atomic<bool> androidLookResetPending { false };
static std::atomic<uint32_t> androidMoveAxes { 0 };
static std::atomic<unsigned> levelTransitionDepth { 0 };
static std::atomic<bool> waitingForLevelFrame { false };

void AndroidMove(float strafe, float forward)
{
    if (!std::isfinite(strafe) || !std::isfinite(forward)) return;
    float const magnitude = sqrtf(strafe*strafe + forward*forward);
    if (magnitude > 1.f) { strafe /= magnitude; forward /= magnitude; }
    auto const x = (int16_t)lrintf(strafe * 32767.f);
    auto const y = (int16_t)lrintf(forward * 32767.f);
    androidMoveAxes.store(uint32_t(uint16_t(x)) | (uint32_t(uint16_t(y)) << 16), std::memory_order_relaxed);
}

void AndroidMovement(float *strafe, float *forward)
{
    uint32_t const axes = androidMoveAxes.load(std::memory_order_relaxed);
    *strafe = int16_t(axes & 0xffff) / 32767.f;
    *forward = int16_t(axes >> 16) / 32767.f;
}

int AndroidPublishedTouchMode(void)
{
    return androidPublishedTouchMode.load(std::memory_order_relaxed);
}

void AndroidPublishTouchMode(void)
{
    // Called by the game thread; Java reads only this scalar snapshot.
    int mode = TOUCH_SCREEN_BLANK_TAP;
    if (!levelTransitionDepth.load() && !waitingForLevelFrame.load() &&
        g_player && (unsigned)myconnectindex < MAXPLAYERS && g_player[myconnectindex].ps)
        mode = AndroidRead(R_TOUCH_MODE);
    androidPublishedTouchMode.store(mode, std::memory_order_relaxed);
}

static void AndroidAccumulateLook(std::atomic<double> &target, double delta)
{
    if (!std::isfinite(delta)) return;
    double previous = target.load(std::memory_order_relaxed);
    while (!target.compare_exchange_weak(previous, previous + delta, std::memory_order_relaxed)) { }
}

void AndroidMapZoom(float scale)
{
    if (scale > 0.f && std::isfinite(scale))
        AndroidAccumulateLook(androidPendingMapZoom, log(clamp(scale, .5f, 2.f)));
}

void AndroidApplyMapZoom(uint16_t *zoom)
{
    double const delta = androidPendingMapZoom.exchange(0.0, std::memory_order_relaxed);
    if (delta != 0.0)
        *zoom = (uint16_t)lrint(clamp(*zoom * exp(clamp(delta, -4.0, 4.0)), 48.0, 2048.0));
}

void AndroidMapPan(float dx, float dy)
{
    AndroidAccumulateLook(androidPendingMapX, dx);
    AndroidAccumulateLook(androidPendingMapY, dy);
}

void AndroidMapRotate(float radians)
{
    AndroidAccumulateLook(androidPendingMapRotation, radians);
}

void AndroidApplyMapNavigation(int32_t *x, int32_t *y, int32_t *angle, uint16_t zoom)
{
    double const dx = androidPendingMapX.exchange(0.0, std::memory_order_relaxed);
    double const dy = androidPendingMapY.exchange(0.0, std::memory_order_relaxed);
    double const radians = androidPendingMapRotation.exchange(0.0, std::memory_order_relaxed);
    if (!ud.scrollmode || zoom == 0)
        return;
    constexpr double angleUnitsPerRadian = 2048.0 / (2.0 * 3.141592653589793);
    *angle = ((*angle & 2047) - int(lrint(radians * angleUnitsPerRadian))) & 2047;
    if (dx == 0.0 && dy == 0.0)
        return;

    // Invert renderDrawMapView's screen transform so the map follows the finger.
    double const unitsPerPixel = 16384.0 / zoom;
    double const screenX = dx * xdim;
    double const screenY = dy * ydim;
    double const cosAngle = sintable[(-*angle) & 2047] / 16384.0;
    double const sinAngle = sintable[(1536 - *angle) & 2047] / 16384.0;
    auto const panX = llround((screenX * cosAngle + screenY * sinAngle) * unitsPerPixel);
    auto const panY = llround((screenY * cosAngle - screenX * sinAngle) * unitsPerPixel);
    *x = clamp<int64_t>(int64_t(*x) - panX, INT32_MIN, INT32_MAX);
    *y = clamp<int64_t>(int64_t(*y) - panY, INT32_MIN, INT32_MAX);
}

uint64_t AndroidHeldButtons(void)
{
    return androidHeldButtons.load();
}

void AndroidResetButtons(void)
{
    androidMoveAxes.store(0, std::memory_order_relaxed);
    androidHeldButtons.store(0);
    androidStickyButtons.store(0);
    lookYawJoystickTarget.store(0.0, std::memory_order_relaxed);
    lookPitchJoystickTarget.store(0.0, std::memory_order_relaxed);
    androidPendingYaw.store(0.0, std::memory_order_relaxed);
    androidPendingPitch.store(0.0, std::memory_order_relaxed);
    androidPendingMapZoom.store(0.0, std::memory_order_relaxed);
    androidPendingMapX.store(0.0, std::memory_order_relaxed);
    androidPendingMapY.store(0.0, std::memory_order_relaxed);
    androidPendingMapRotation.store(0.0, std::memory_order_relaxed);
    androidLookResetPending.store(true, std::memory_order_relaxed);
}

void AndroidBeginLevelTransition()
{
    if (levelTransitionDepth.fetch_add(1) == 0)
    {
        AndroidPublishTouchMode();
        AndroidResetButtons();
    }
}

bool AndroidHasUnpresentedLevel()
{
    return waitingForLevelFrame.load();
}

void AndroidFinishLevelPresentation()
{
    if (waitingForLevelFrame.exchange(false))
    {
        AndroidResetButtons();
        AndroidPublishTouchMode();
    }
}

void AndroidEndLevelTransition()
{
    if (levelTransitionDepth.load() == 1)
    {
        AndroidResetButtons();
        CONTROL_ButtonState = 0;
        CONTROL_ButtonHeldState = 0;

        // A save can restore the previous camera sample from a different
        // tick. Start interpolation from the loaded pose.
        if (g_player && (unsigned)myconnectindex < MAXPLAYERS && g_player[myconnectindex].ps)
        {
            auto *player = g_player[myconnectindex].ps;
            if ((player->gm & (MODE_GAME | MODE_DEMO)) == MODE_GAME)
            {
                player->opos = player->pos;
                player->oq16ang = player->q16ang;
                player->oq16horiz = player->q16horiz;
                player->oq16horizoff = player->q16horizoff;
                player->opyoff = player->pyoff;
                waitingForLevelFrame.store(true);
            }
        }
    }
    if (levelTransitionDepth.fetch_sub(1) == 1)
        AndroidPublishTouchMode();
}

void AndroidTimer(int tics) { G_InitTimer(tics);  }

int AndroidKeyEvent(int state, int code,int unicode)
{
    LOGI("AndroidKeyEvent %d %d %d",state,(SDL_Scancode)code,unicode);
    SDL_Event event = {};
    event.type = state ? SDL_KEYDOWN : SDL_KEYUP;
    event.key.state = state ? SDL_PRESSED : SDL_RELEASED;
    event.key.keysym.scancode = (SDL_Scancode)code;
    event.key.keysym.sym = SDL_GetKeyFromScancode((SDL_Scancode)code);
    SDL_PushEvent(&event);
    SDL_EventState(SDL_TEXTINPUT, SDL_ENABLE);

    // if (code == 42)
    //    unicode = 42;

    if (state)
    {
        //if (unicode < 128)
        {
            sdl_text[0] = unicode;
            sdl_text[1] = 0;

            SDL_Event textEvent = {};
            textEvent.type = SDL_TEXTINPUT;
            SDL_strlcpy(textEvent.text.text, sdl_text, sizeof(textEvent.text.text));
            int posted = SDL_PushEvent(&textEvent);
            LOGI("posted = %d",posted);
        }

        if (state == 2)
            AndroidKeyEvent(0, code, unicode);
    }

    return 0;
}

void AndroidMouseMenu(float x,float y)
{
    SDL_Event event = {};
    event.type = SDL_MOUSEMOTION;
    event.motion.x = (int)x;
    event.motion.y = (int)y;
    SDL_PushEvent(&event);
}

void AndroidMouseMenuButton(int state,int button)
{
    SDL_Event event = {};
    event.type = state ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    event.button.which = SDL_TOUCH_MOUSEID;
    event.button.button = button;
    event.button.state = state ? SDL_PRESSED : SDL_RELEASED;
    SDL_PushEvent(&event);
}

void changeActionState(int state, int action)
{
    if (state)
    {
        //BUTTONSET(action,1);
        androidHeldButtons.fetch_or(uint64_t(1) << action);
        androidStickyButtons.fetch_or(uint64_t(1) << action);
        return;
    }

    //BUTTONCLEAR(action);
    androidHeldButtons.fetch_and(~(uint64_t(1) << action));
}

void AndroidAction(int state, int action)
{
    LOGI("AndroidAction action = %d, state = %d", action, state);

    if (action >= MENU_UP && action <= MENU_BACK)
    {
        int const sdl_code [] = { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,
                SDL_SCANCODE_RIGHT, SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE };
        AndroidKeyEvent(state, sdl_code[action-MENU_UP], 0);
        return;
    }
    else
    {
        //if (AndroidRead(READ_SCREEN_MODE) != TOUCH_SCREEN_GAME) //If not in game don't do any of this
        ///     return;

        //Special toggle for crouch, NOT when using jetpack or in water
        if (droidinput.toggleCrouch)
        {
            int lotag = sector[g_player[myconnectindex].ps->cursectnum].lotag;

            if (droidinput.crouchToggleState && (lotag == ST_2_UNDERWATER || lotag == ST_1_ABOVE_WATER))
            {
                droidinput.crouchToggleState = 0;
                if (action == gamefunc_Crouch)
                    state = 0;
                else AndroidAction(0, gamefunc_Crouch);
            }

            if (action == gamefunc_Crouch)
            {
                if (!g_player[myconnectindex].ps->jetpack_on && g_player[myconnectindex].ps->on_ground &&
                    lotag != ST_2_UNDERWATER && lotag != ST_1_ABOVE_WATER)
                {
                    if (state)
                        droidinput.crouchToggleState = !droidinput.crouchToggleState;

                    state = droidinput.crouchToggleState;
                }
            }

        }

        //Check if jumping while crouched
        if (action == gamefunc_Jump)
        {
            if (droidinput.crouchToggleState)
            {
                droidinput.crouchToggleState = 0;
                changeActionState(0, gamefunc_Crouch);
            }
            else
                changeActionState(state, action);
        }
        else
            changeActionState(state, action);

        if (state == 2)
            AndroidAction(0, action);

        // LOGI("AndroidAction state = 0x%016llX", CONTROL_ButtonState);
    }
}

float const deadRegion = 0.15f;


float analogCalibrate(float v)
{
    float const magnitude = fabsf(v);
    if (magnitude <= deadRegion)
        return 0.f;
    float const calibrated = (magnitude - deadRegion) / (1.f - deadRegion);
    return copysignf(calibrated, v);
}

//Need these NAN check as not cumulative.
void AndroidLook(float yaw, float pitch)
{
    if (levelTransitionDepth.load() || waitingForLevelFrame.load()) return;
    AndroidAccumulateLook(androidPendingPitch, pitch);
    AndroidAccumulateLook(androidPendingYaw, yaw);
}

void AndroidLookJoystick(float yaw, float pitch)
{
    if (levelTransitionDepth.load() || waitingForLevelFrame.load()) return;
    if (!isnan(pitch))
        lookPitchJoystickTarget.store(analogCalibrate(pitch), std::memory_order_relaxed);

    if (!isnan(yaw))
        lookYawJoystickTarget.store(analogCalibrate(yaw), std::memory_order_relaxed);
}

static int android_pause_owned = 0;

extern "C" void AndroidPauseGame(int paused)
{
    if (paused) AndroidClosePerformanceSession();
    if (paused && !android_pause_owned && !ud.pause_on)
    {
        ud.pause_on = 1;
        android_pause_owned = 1;
    }
    else if (!paused && android_pause_owned)
    {
        ud.pause_on = 0;
        android_pause_owned = 0;
    }

    int const shouldPause = ud.pause_on != 0;
    S_PauseSounds(shouldPause);
    S_PauseMusic(shouldPause);
}

void AndroidOSD(const char * cmd)
{
    OSD_Dispatch(cmd);
}

static std::atomic<bool> consoleShown{false};
void AndroidSetConsoleShown(int onf)
{
    consoleShown = onf;
}

extern int inExtraScreens; //In game.c
int32_t AndroidRead(portableread_t r)
{
    int32_t rv;

    switch (r)
    {
    case R_TOUCH_MODE:
        if (g_animPtr || inExtraScreens)
            rv = TOUCH_SCREEN_BLANK_TAP;
        else if (consoleShown)
            rv = TOUCH_SCREEN_CONSOLE;
        else if ((g_player[myconnectindex].ps->gm & MODE_MENU) && (g_currentMenu == MENU_USERMAP || g_currentMenu == MENU_NETUSERMAP))
            rv = TOUCH_SCREEN_USERMAP;
        else if ((g_player[myconnectindex].ps->gm & MODE_MENU) == MODE_MENU && g_currentMenu != MENU_MAIN)
            rv = (m_currentMenu && m_currentMenu->type == Verify && totalclock > (m_animation.length + m_animation.start)) ? TOUCH_SCREEN_YES_NO : TOUCH_SCREEN_MENU;
        else if ((g_player[myconnectindex].ps->gm & MODE_MENU) == MODE_MENU && g_currentMenu == MENU_MAIN)
            rv = TOUCH_SCREEN_MENU_NOBACK;
        else if (ud.overhead_on && (g_player[myconnectindex].ps->gm & MODE_GAME))
            rv = TOUCH_SCREEN_AUTOMAP;
        else if ((g_player[myconnectindex].ps->gm & MODE_GAME))
            if (AndroidRead(R_PLAYER_DEAD_FLAG))
                rv = TOUCH_SCREEN_BLANK_TAP;
            else
                rv = TOUCH_SCREEN_GAME;
        else
            rv = TOUCH_SCREEN_BLANK_TAP;
         break;
    case R_PLAYER_GOTWEAPON:
        rv = g_player[myconnectindex].ps->gotweapon; break;
    case R_UD_OVERHEAD_ON:
        rv = 0; break;//ud.overhead_on != 0;  break;// ud.overhead_on ranges from 0-2
    case R_UD_SCROLLMODE:
        rv = ud.scrollmode; break;
    case R_PLAYER_LASTWEAPON:
        rv = droidinput.lastWeapon;
        if ((unsigned)rv < MAX_WEAPONS && !g_player[myconnectindex].ps->ammo_amount[rv])
            rv = -1;
        break;
    case R_GAME_PAUSED:
        rv = ud.pause_on != 0; break;
    case R_PLAYER_DEAD_FLAG:
        rv = g_player[myconnectindex].ps->dead_flag; break;
    case R_PLAYER_INV_AMOUNT:
        rv = 0;
        for (bssize_t i = 0; i < GET_MAX; i++)
        {
            if (g_player[myconnectindex].ps->inv_amount[i])
                rv += (1 << i);
        }
        break;
    case R_SOMETHINGONPLAYER:
        rv = g_player[myconnectindex].ps->somethingonplayer != -1;
        break;
    default:
        rv = 0; break;
    }

    return rv;
}

static float map_zoom,map_dx,map_dy = 0;

void AndroidAutomapControl(float zoom,float dx,float dy)
{
    map_zoom += zoom;
    map_dx += dx;
    map_dy += dy;
}

///This stuff is called from the game/engine

extern void  CONTROL_Android_ScrollMap(int32_t *angle,int32_t *x, int32_t *y, uint16_t *zoom )
{

    *x += ((int)(map_dx * -30000)*sintable[(512+2048-*angle)&2047])>>14;
    *y += ((int)(map_dy * -30000)*sintable[(512+1024-512-*angle)&2047])>>14;

//    *zoom += map_zoom * 2000;
    //*angle = 0;
    map_dx = map_dy = map_zoom = 0;
}

void CONTROL_Android_SetLastWeapon(int w)
{
    droidinput.lastWeapon = w;
}

void CONTROL_Android_ClearButton(int32_t whichbutton)
{
    androidHeldButtons.fetch_and(~(uint64_t(1) << whichbutton));
}

void CONTROL_Android_PollDevices(ControlInfo *info)
{
    //LOGI("CONTROL_Android_PollDevices %f %f",forwardmove,sidemove);
    //LOGI("CONTROL_Android_PollDevices %f %f",droidinput.pitch,droidinput.yaw);

    // Rednukem reads movement through the controller axes.
    if (levelTransitionDepth.load() || waitingForLevelFrame.load())
    {
        info->dx = info->dz = info->dpitch = info->dyaw = 0;
        CONTROL_ButtonState = 0;
        return;
    }
    constexpr float axisExtent = 32767.f;
    float side, forward;
    AndroidMovement(&side, &forward);
    info->dx = (int32_t)lrintf(side * axisExtent);
    info->dz = (int32_t)lrintf(-forward * axisExtent);
    if (androidLookResetPending.exchange(false, std::memory_order_relaxed))
        droidinput.pitch_joystick = droidinput.yaw_joystick = 0.0;
    droidinput.pitch = androidPendingPitch.exchange(0.0, std::memory_order_relaxed);
    droidinput.yaw = androidPendingYaw.exchange(0.0, std::memory_order_relaxed);
    // Keep slider values within Rednukem's 1..9 range and restore the default for invalid input.
    auto normalizeSensitivity = [](float value) {
        return std::isfinite(value) ? clamp(value, 1.f, 9.f) : 5.f;
    };
    droidinput.pitch_sens = normalizeSensitivity(droidinput.pitch_sens);
    droidinput.yaw_sens = normalizeSensitivity(droidinput.yaw_sens);
    constexpr float swipeGain = 2.f;
    // Rednukem converts the standing controller axes with gains of 24 and 12.
    constexpr float yawScale = 64.f / 24.f;
    constexpr float pitchScale = 16.f / 12.f;
    // Smooth touch sampling jitter while keeping the stick responsive.
    droidinput.pitch_joystick += (lookPitchJoystickTarget.load(std::memory_order_relaxed) * droidinput.pitch_sens / 5.f - droidinput.pitch_joystick) * 0.45;
    droidinput.yaw_joystick += (lookYawJoystickTarget.load(std::memory_order_relaxed) * droidinput.yaw_sens / 5.f - droidinput.yaw_joystick) * 0.45;
    info->dpitch =
    (int32_t)nearbyintf(pitchScale * (droidinput.pitch * ANDROIDLOOKFACTOR * swipeGain * droidinput.pitch_sens / 5.f + droidinput.pitch_joystick * ANDROIDPITCHFACTORJOYSTICK * 4.f));
    info->dyaw =
    (int32_t)nearbyintf(yawScale * (-droidinput.yaw * ANDROIDLOOKFACTOR * swipeGain * droidinput.yaw_sens / 5.f - droidinput.yaw_joystick * ANDROIDYAWFACTORJOYSTICK * 2.5f));

    droidinput.pitch = droidinput.yaw = 0.f;
    droidinput.functionHeld = androidHeldButtons.load();
    droidinput.functionSticky = androidStickyButtons.exchange(0);
    CONTROL_ButtonState = droidinput.functionSticky | droidinput.functionHeld;

    //LOGI("poll state = 0x%016llX",CONTROL_ButtonState);
}

#if defined __GNUC__
# pragma GCC diagnostic pop
#endif
int32_t g_bloodCMCompat = 0;
