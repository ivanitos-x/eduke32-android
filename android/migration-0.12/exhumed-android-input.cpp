#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <mutex>

#include "SDL.h"
#include "android_sdl_key_event.h"
#include "android_core_input.h"
#include "android_touch_settings.h"
#include "android_menu_runtime.h"
#include "android_exact_axis_mailbox.h"
#include "config.h"
#include "control.h"
#include "engine.h"
#include "exhumed.h"

// Use the same gesture mailbox and inverse Build map transform as Duke and Blood.
extern "C" {
#include "android_map_gestures.inc"
}

#if defined(__GNUC__)
__attribute__((visibility("hidden")))
#endif
CoreInput::TouchSettingsOwner &ExhumedTouchOwner()
{
    static CoreInput::TouchSettingsOwner owner;
    static std::once_flag opened;
    if (auto const *path=std::getenv("EDUKE32_TOUCH_SETTINGS"))
        std::call_once(opened,[&]{ owner.open(path,CoreInput::Settings{}); });
    return owner;
}

namespace {
constexpr int kBlankTouch=1,kMenuTouch=3,kGameTouch=5,kMapTouch=6,kConsoleTouch=7;
int gameplayTouchMode() { return nMapMode && !nFreeze ? kMapTouch : kGameTouch; }

CoreInput::ButtonMailbox buttons;
CoreInput::ExactAxisMailbox movement;
std::atomic<float> yawStick{0}, pitchStick{0};
std::atomic<int> yawDelta{0}, pitchDelta{0}, touchMode{1};
std::atomic<bool> paused{false}, quitRequested{false};
std::atomic<int> menuTap{-1}, menuHover{-1};
constexpr float touchLookGain = 2.f;
std::mutex sensitivityPointerMutex;
bool sensitivityPage=false, sensitivityPressed=false;
SDL_FingerID sensitivityFinger=0;
void ClearSensitivityPointer()
{
    sensitivityPressed=false;
    AndroidMenuClearPointers();
}
void CancelSensitivityPointer()
{
    std::lock_guard<std::mutex> lock(sensitivityPointerMutex);
    if(sensitivityPage) { ClearSensitivityPointer(); AndroidMenuPushPointer({3,0,0}); }
}

int SDLCALL WatchMenuTap(void *, SDL_Event *event)
{
    if (touchMode.load() == 3 && (event->type == SDL_FINGERUP ||
        event->type == SDL_FINGERDOWN || event->type == SDL_FINGERMOTION))
    {
        auto const &finger = event->tfinger;
        {
            std::lock_guard<std::mutex> lock(sensitivityPointerMutex);
            if(sensitivityPage)
            {
                bool const valid=std::isfinite(finger.x) && std::isfinite(finger.y) &&
                    finger.x>=0.f && finger.x<=1.f && finger.y>=0.f && finger.y<=1.f;
                if(event->type==SDL_FINGERDOWN && !sensitivityPressed && valid)
                {
                    sensitivityPressed=true;
                    sensitivityFinger=finger.fingerId;
                    AndroidMenuPushPointer({0,finger.x,finger.y});
                }
                else if(sensitivityPressed && sensitivityFinger==finger.fingerId)
                {
                    if(!valid) { AndroidMenuPushPointer({3,0,0}); sensitivityPressed=false; }
                    else if(event->type==SDL_FINGERMOTION) AndroidMenuPushPointer({1,finger.x,finger.y});
                    else if(event->type==SDL_FINGERUP)
                    {
                        AndroidMenuPushPointer({2,finger.x,finger.y});
                        sensitivityPressed=false;
                    }
                }
                return 0;
            }
        }
        int const position = finger.x >= 0.f && finger.x <= 1.f &&
            finger.y >= 0.f && finger.y <= 1.f
            ? int(finger.x * 320.f) | (int(finger.y * 200.f) << 10) : -1;
        if (event->type == SDL_FINGERUP)
        {
            menuTap.store(position);
            menuHover.store(-1);
        }
        else
            menuHover.store(position);
    }
    return 0;
}

int TranslateDukeAction(int action)
{
    switch (action)
    {
    case 0: return gamefunc_Move_Forward;
    case 1: return gamefunc_Move_Backward;
    case 5: return gamefunc_Fire;
    case 6: return gamefunc_Open;
    case 7: return gamefunc_Run;
    case 9: return gamefunc_Jump;
    case 10: return gamefunc_Crouch;
    case 15: return gamefunc_Strafe_Left;
    case 16: return gamefunc_Strafe_Right;
    case 29: return gamefunc_Inventory;
    case 30: return gamefunc_Inventory_Left;
    case 31: return gamefunc_Inventory_Right;
    case 38: return gamefunc_Map;
    case 50: return gamefunc_Next_Weapon;
    case 51: return gamefunc_Previous_Weapon;
    default: return -1;
    }
}
}

extern "C" int32_t g_bloodCMCompat = 0;

extern "C" int AndroidKeyEvent(int down, int key, int)
{
    return AndroidPushKeyEvent(down, key);
}

extern "C" void AndroidAction(int down, int action)
{
    constexpr SDL_Scancode keys[] = { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT,
        SDL_SCANCODE_RIGHT, SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE };
    if (action >= 0x200 && action < 0x206)
    {
        AndroidKeyEvent(down, keys[action - 0x200], 0);
        return;
    }
    int const mapped = TranslateDukeAction(action);
    if (mapped < 0) return;
    buttons.button(mapped, down != 0);
}

extern "C" void AndroidMove(float side, float forward)
{
    movement.store(side, forward);
}
extern "C" void AndroidLook(float yaw, float pitch)
{
    if (!std::isfinite(yaw) || !std::isfinite(pitch)) return;
    auto const settings=ExhumedTouchOwner().snapshot();
    yawDelta.fetch_add(lrintf(-yaw * 3200.f * touchLookGain * (settings.axes.yaw/5.f)));
    pitchDelta.fetch_add(lrintf(pitch * 3200.f * touchLookGain * (settings.axes.pitch/5.f) * (settings.inverted(false)?-1.f:1.f)));
}
extern "C" void AndroidLookJoystick(float yaw, float pitch)
{
    if (!std::isfinite(yaw) || !std::isfinite(pitch)) return;
    yawStick.store(yaw);
    pitchStick.store(pitch);
}
extern "C" void AndroidResetButtons()
{
    buttons.reset();
    CancelSensitivityPointer();
    AndroidMove(0, 0);
    AndroidLookJoystick(0, 0);
    yawDelta.store(0);
    pitchDelta.store(0);
    AndroidResetMapGestures();
}

extern "C" int AndroidPublishedTouchMode() { return touchMode.load(); }
int ExhumedBeginInterstitial()
{
    AndroidResetButtons();
    return touchMode.exchange(kBlankTouch);
}

void ExhumedEndInterstitial(int mode)
{
    AndroidResetButtons();
    touchMode.store(mode==kGameTouch || mode==kMapTouch ? gameplayTouchMode() : mode);
}

void ExhumedSetTouchMenu(bool menu)
{
    AndroidResetButtons();
    menuTap.store(-1);
    menuHover.store(-1);
    touchMode.store(menu ? kMenuTouch : gameplayTouchMode());
    if (menu) SDL_AddEventWatch(WatchMenuTap, nullptr);
    else SDL_DelEventWatch(WatchMenuTap, nullptr);
}
#if defined(__GNUC__)
__attribute__((visibility("hidden")))
#endif
void ExhumedSetSensitivityPage(bool active)
{
    std::lock_guard<std::mutex> lock(sensitivityPointerMutex);
    ClearSensitivityPointer();
    sensitivityPage=active;
    menuTap.store(-1);
    menuHover.store(-1);
}
int ExhumedReadMenuTap() { return menuTap.exchange(-1); }
int ExhumedReadMenuHover() { return menuHover.load(); }
extern "C" void AndroidPublishTouchMode()
{
    int const previous=touchMode.load();
    if (previous!=kGameTouch && previous!=kMapTouch) return;
    int const mode=gameplayTouchMode();
    if (previous!=mode)
    {
        AndroidResetButtons();
        touchMode.store(mode);
    }
}
extern "C" void AndroidPauseGame(int value)
{
    paused.store(value != 0);
    AndroidResetButtons();
}
extern "C" void G_Shutdown() { quitRequested.store(true); }
bool ExhumedQuitRequested() { return quitRequested.load(); }
void AndroidSetConsoleShown(int shown) {
    AndroidResetButtons();
    touchMode.store(shown ? kConsoleTouch : gameplayTouchMode());
}

// Called only on the game/render thread, after native follow/scroll position
// is updated. The mailbox is also drained on touch-mode transitions.
void ExhumedApplyMapGestures(int32_t &x,int32_t &y,int16_t &angle,int &zoom,int &follow)
{
    if (touchMode.load()!=kMapTouch || paused.load())
    {
        AndroidResetMapGestures();
        return;
    }
    zoom=AndroidConsumeMapZoom(zoom,48,2048);
    int32_t a=angle;
    if (AndroidConsumeMapNavigation(&x,&y,&a,zoom,true))
    {
        angle=int16_t(a);
        follow=0;
    }
}

void CONTROL_Android_ClearButton(int button)
{
    buttons.clear(button, true);
}
void CONTROL_Android_PollDevices(ControlInfo *info)
{
    int const mode=touchMode.load();
    if (paused.load() || (mode!=kGameTouch && mode!=kMapTouch))
    {
        CONTROL_ButtonState = 0;
        return;
    }
    if (mode==kMapTouch)
    {
        // Map/escape controls remain available; gestures never steer gameplay.
        yawDelta.store(0);
        pitchDelta.store(0);
        CONTROL_ButtonState = buttons.held() | buttons.consumePressed();
        return;
    }
    auto const axes = movement.load();
    auto const settings=ExhumedTouchOwner().snapshot();
    info->dx += lrintf(axes.side * 32767.f * (settings.axes.strafe/5.f));
    info->dz -= lrintf(axes.forward * 32767.f * (settings.axes.forward/5.f));
    info->dyaw += yawDelta.exchange(0) - lrintf(yawStick.load() * 5000.f * touchLookGain * (settings.axes.yaw/5.f));
    info->dpitch += pitchDelta.exchange(0) + lrintf(pitchStick.load() * 8000.f * touchLookGain * (settings.axes.pitch/5.f) * (settings.inverted(false)?-1.f:1.f));
    CONTROL_ButtonState = buttons.held() | buttons.consumePressed();
}
