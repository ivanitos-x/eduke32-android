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
#include "android_sdl_key_event.h"
#include "android_pause_ownership.h"
#include <android/log.h>
#include <atomic>
#include "android_core_input.h"
#include "android_redneck_touch_settings.h"
#include <cstdlib>

#if defined __GNUC__
# pragma GCC diagnostic push
# pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

#define LOGI(...) ((void)__android_log_print(ANDROID_LOG_INFO,"DUKE", __VA_ARGS__))

static char sdl_text[2];

droidinput_t droidinput;

namespace {
CoreInput::TouchSettingsOwner touchSettings;
void RR_SyncTouchMenu()
{
    auto const current=touchSettings.snapshot();
    droidinput.pitch_sens=current.axes.pitch;
    droidinput.yaw_sens=current.axes.yaw;
    droidinput.forward_sens=current.axes.forward;
    droidinput.strafe_sens=current.axes.strafe;
    // Redneck's old invertLook was never used in its touch poll. Do not
    // borrow the independent physical mouse ud.mouseflip default.
    droidinput.invertLook=current.inverted(false);
}
bool RR_TouchEdited(CoreInput::TouchEdit status)
{
    if(status!=CoreInput::TouchEdit::Applied && status!=CoreInput::TouchEdit::Unchanged) return false;
    RR_SyncTouchMenu();return true;
}
}
namespace RedneckTouchSettings {
void open(float legacyPitch,float legacyYaw)
{
    touchSettings.open(std::getenv("EDUKE32_TOUCH_SETTINGS"), {legacyPitch,legacyYaw,5.f,5.f});
    RR_SyncTouchMenu();
}
bool setStep(CoreInput::TouchAxis axis,int index){return RR_TouchEdited(touchSettings.setStep(axis,index));}
bool step(CoreInput::TouchAxis axis,int direction){return RR_TouchEdited(touchSettings.step(axis,direction));}
bool setInvert(bool enabled){return RR_TouchEdited(touchSettings.setInvert(enabled?CoreInput::TouchInvert::Inverted:CoreInput::TouchInvert::Normal));}
}


// The Android UI and the SDL game loop run on different threads. A release
// must not race with polling or get overwritten by another button's update.
static CoreInput::ButtonMailbox androidButtons;
static std::atomic<int> androidPublishedTouchMode { TOUCH_SCREEN_BLANK_TAP };
static std::atomic<double> lookYawJoystickTarget { 0.0 }, lookPitchJoystickTarget { 0.0 };
static std::atomic<double> androidPendingYaw { 0.0 }, androidPendingPitch { 0.0 };
static std::atomic<bool> androidLookResetPending { false };
static std::atomic<uint32_t> androidMoveAxes { 0 };
static std::atomic<unsigned> levelTransitionDepth { 0 };
static std::atomic<bool> waitingForLevelFrame { false };

void AndroidMove(float strafe, float forward)
{
    auto const packed = CoreInput::packMovement(strafe, forward);
    if (packed.valid)
        androidMoveAxes.store(packed.axes, std::memory_order_relaxed);
}

void AndroidMovement(float *strafe, float *forward)
{
    CoreInput::unpackMovement(androidMoveAxes.load(std::memory_order_relaxed), strafe, forward);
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

#include "android_map_gestures.inc"

void AndroidApplyMapZoom(uint16_t *zoom)
{
    *zoom = (uint16_t)AndroidConsumeMapZoom(*zoom, 48, 2048);
}

void AndroidApplyMapNavigation(int32_t *x, int32_t *y, int32_t *angle, uint16_t zoom)
{
    AndroidConsumeMapNavigation(x, y, angle, zoom, ud.scrollmode);
}

uint64_t AndroidHeldButtons(void)
{
    return androidButtons.held();
}

void AndroidResetButtons(void)
{
    androidMoveAxes.store(0, std::memory_order_relaxed);
    androidButtons.reset();
    lookYawJoystickTarget.store(0.0, std::memory_order_relaxed);
    lookPitchJoystickTarget.store(0.0, std::memory_order_relaxed);
    androidPendingYaw.store(0.0, std::memory_order_relaxed);
    androidPendingPitch.store(0.0, std::memory_order_relaxed);
    AndroidResetMapGestures();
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
    AndroidPushKeyEvent(state, code);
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
    androidButtons.button(action, state != 0);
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
    AndroidPauseOwnership::apply(paused, android_pause_owned, ud.pause_on,
                                 AndroidClosePerformanceSession, S_PauseSounds, S_PauseMusic);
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
    androidButtons.clear(whichbutton, false);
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
    auto const touch=touchSettings.snapshot();
    CoreInput::scaleTouchMovement(side,forward,touch.axes);
    info->dx = (int32_t)lrintf(side * axisExtent);
    info->dz = (int32_t)lrintf(-forward * axisExtent);
    if (androidLookResetPending.exchange(false, std::memory_order_relaxed))
        droidinput.pitch_joystick = droidinput.yaw_joystick = 0.0;
    droidinput.pitch = androidPendingPitch.exchange(0.0, std::memory_order_relaxed);
    droidinput.yaw = androidPendingYaw.exchange(0.0, std::memory_order_relaxed);
    constexpr float swipeGain = 2.f;
    // Rednukem converts the standing controller axes with gains of 24 and 12.
    constexpr float yawScale = 64.f / 24.f;
    constexpr float pitchScale = 16.f / 12.f;
    // Smooth touch sampling jitter while keeping the stick responsive.
    droidinput.pitch_joystick += (lookPitchJoystickTarget.load(std::memory_order_relaxed) * touch.axes.pitch / 5.f - droidinput.pitch_joystick) * 0.45;
    droidinput.yaw_joystick += (lookYawJoystickTarget.load(std::memory_order_relaxed) * touch.axes.yaw / 5.f - droidinput.yaw_joystick) * 0.45;
    float const signedPitchScale = touch.inverted(false) ? -pitchScale : pitchScale;
    info->dpitch =
    (int32_t)nearbyintf(signedPitchScale * (droidinput.pitch * ANDROIDLOOKFACTOR * swipeGain * touch.axes.pitch / 5.f + droidinput.pitch_joystick * ANDROIDPITCHFACTORJOYSTICK * 4.f));
    info->dyaw =
    (int32_t)nearbyintf(yawScale * (-droidinput.yaw * ANDROIDLOOKFACTOR * swipeGain * touch.axes.yaw / 5.f - droidinput.yaw_joystick * ANDROIDYAWFACTORJOYSTICK * 2.5f));

    droidinput.pitch = droidinput.yaw = 0.f;
    droidinput.functionHeld = androidButtons.held();
    droidinput.functionSticky = androidButtons.consumePressed();
    CONTROL_ButtonState = droidinput.functionSticky | droidinput.functionHeld;

    //LOGI("poll state = 0x%016llX",CONTROL_ButtonState);
}

#if defined __GNUC__
# pragma GCC diagnostic pop
#endif
int32_t g_bloodCMCompat = 0;
