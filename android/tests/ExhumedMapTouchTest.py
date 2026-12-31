"""Compile the production Exhumed adapter and common gesture code against host input stubs."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[2]
adapter=root/'android/migration-0.12/exhumed-android-input.cpp'
shared=root/'source/build/include'
stubs={
    "SDL.h": r"""
#pragma once
#define SDLCALL
enum SDL_Scancode {SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,
SDL_SCANCODE_RETURN,SDL_SCANCODE_ESCAPE};
enum {SDL_FINGERUP,SDL_FINGERDOWN,SDL_FINGERMOTION,SDL_KEYDOWN,SDL_KEYUP,SDL_PRESSED,SDL_RELEASED};
using SDL_FingerID=long long;
struct SDL_Event {int type; struct {float x,y;SDL_FingerID fingerId;} tfinger; struct {int state;struct {SDL_Scancode scancode;int sym;} keysym;} key;};
inline int SDL_GetKeyFromScancode(SDL_Scancode k){return int(k);}
inline int SDL_PushEvent(SDL_Event*){return 1;}
inline int(*watcher)(void*,SDL_Event*)=nullptr;
inline void SDL_AddEventWatch(int(*watch)(void*,SDL_Event*),void*){watcher=watch;}
inline void SDL_DelEventWatch(int(*)(void*,SDL_Event*),void*){watcher=nullptr;}
""",
    "config.h": r"""
#pragma once
enum {gamefunc_Move_Forward,gamefunc_Move_Backward,gamefunc_Fire,gamefunc_Open,gamefunc_Run,
gamefunc_Jump,gamefunc_Crouch,gamefunc_Strafe_Left,gamefunc_Strafe_Right,
gamefunc_Inventory,gamefunc_Inventory_Left,gamefunc_Inventory_Right,gamefunc_Map,
gamefunc_Next_Weapon,gamefunc_Previous_Weapon};
""",
    "control.h": r"""
#pragma once
#include <cstdint>
struct ControlInfo{int dx,dz,dyaw,dpitch;};
inline uint64_t CONTROL_ButtonState;
""",
    "engine.h": r"""
#pragma once
#include <cstdint>
template<class T> constexpr T clamp(T x,T low,T high){return x<low?low:x>high?high:x;}
inline int xdim=1000,ydim=500;
inline int16_t sintable[2048];
""",
    "exhumed.h": r"""
#pragma once
inline short nMapMode=0,nFreeze=0;
"""
}
fixture=r"""
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <cstdlib>
#include <filesystem>
#include "SDL.h"
#include "android_touch_settings.h"
#include "android_menu_runtime.h"
#include "engine.h"
#include "control.h"
#include "config.h"
#include "exhumed.h"
extern "C" int AndroidPushKeyEvent(int, int) { return 1; }
extern "C" int AndroidPublishedTouchMode();
extern "C" void AndroidPublishTouchMode();
extern "C" void AndroidAction(int,int);
extern "C" void AndroidMapZoom(float);
extern "C" void AndroidMapPan(float,float);
extern "C" void AndroidMapRotate(float);
extern "C" void AndroidMove(float,float);
extern "C" void AndroidLook(float,float);
extern "C" void AndroidPauseGame(int);
extern void ExhumedSetTouchMenu(bool);
extern int ExhumedBeginInterstitial();
extern void ExhumedEndInterstitial(int);
extern void AndroidSetConsoleShown(int);
extern void ExhumedApplyMapGestures(int32_t&,int32_t&,int16_t&,int&,int&);
extern void CONTROL_Android_PollDevices(ControlInfo*);
extern CoreInput::TouchSettingsOwner &ExhumedTouchOwner();
extern void ExhumedSetSensitivityPage(bool);
extern "C" void AndroidLookJoystick(float,float);
extern int ExhumedReadMenuTap();
static void finger(int type,float x,float y,long long id){
    SDL_Event e{};e.type=type;e.tfinger={x,y,id};assert(watcher);watcher(nullptr,&e);
}
int main(){
    _putenv_s("EDUKE32_TOUCH_SETTINGS","touch-test.cfg");
    for(int i=0;i<2048;++i)sintable[i]=int16_t(std::lrint(std::sin(i*3.141592653589793/1024)*16384));
    assert(AndroidPublishedTouchMode()==1);
    ExhumedSetTouchMenu(true);assert(AndroidPublishedTouchMode()==3);
    nMapMode=1;AndroidPublishTouchMode();assert(AndroidPublishedTouchMode()==3);
    ExhumedSetTouchMenu(false);assert(AndroidPublishedTouchMode()==6);
    int32_t x=0,y=0;int16_t angle=0;int zoom=1000,follow=1;
    AndroidMapZoom(2);ExhumedApplyMapGestures(x,y,angle,zoom,follow);assert(zoom==2000&&follow==1);
    AndroidMapZoom(2);ExhumedApplyMapGestures(x,y,angle,zoom,follow);assert(zoom==2048);
    for(int i=0;i<10;++i)AndroidMapZoom(.5f);
    ExhumedApplyMapGestures(x,y,angle,zoom,follow);
    for(int i=0;i<10;++i)AndroidMapZoom(.5f);
    ExhumedApplyMapGestures(x,y,angle,zoom,follow);assert(zoom==48);
    zoom=1000;
    AndroidMapPan(.25f,.25f);ExhumedApplyMapGestures(x,y,angle,zoom,follow);
    assert(x==2048&&y==-4096&&follow==0);
    AndroidMapRotate(float(3.141592653589793/2));ExhumedApplyMapGestures(x,y,angle,zoom,follow);
    assert(angle==1536);
    AndroidMapZoom(std::numeric_limits<float>::infinity());AndroidMapPan(NAN,NAN);AndroidMapRotate(NAN);
    ExhumedApplyMapGestures(x,y,angle,zoom,follow);assert(x==2048&&y==-4096&&zoom==1000&&angle==1536);
    AndroidMove(1,1);AndroidLook(.2f,.2f);AndroidAction(1,38);ControlInfo mapped{};
    CONTROL_Android_PollDevices(&mapped);
    assert(CONTROL_ButtonState==(uint64_t(1)<<gamefunc_Map));assert(!mapped.dx&&!mapped.dz&&!mapped.dyaw&&!mapped.dpitch);
    AndroidAction(0,38);
    nMapMode=2;AndroidPublishTouchMode();assert(AndroidPublishedTouchMode()==6);
    AndroidMapPan(.25f,0);nMapMode=0;AndroidPublishTouchMode();assert(AndroidPublishedTouchMode()==5);
    nMapMode=1;AndroidPublishTouchMode();assert(AndroidPublishedTouchMode()==6);
    ExhumedApplyMapGestures(x,y,angle,zoom,follow);assert(x==2048&&y==-4096);
    AndroidPauseGame(1);AndroidMapZoom(2);ExhumedApplyMapGestures(x,y,angle,zoom,follow);assert(zoom==1000);
    AndroidPauseGame(0);ExhumedApplyMapGestures(x,y,angle,zoom,follow);assert(zoom==1000);
    AndroidSetConsoleShown(1);assert(AndroidPublishedTouchMode()==7);AndroidPublishTouchMode();assert(AndroidPublishedTouchMode()==7);
    AndroidSetConsoleShown(0);assert(AndroidPublishedTouchMode()==6);
    auto saved=ExhumedBeginInterstitial();assert(saved==6&&AndroidPublishedTouchMode()==1);
    AndroidPublishTouchMode();assert(AndroidPublishedTouchMode()==1);
    ExhumedEndInterstitial(saved);assert(AndroidPublishedTouchMode()==6);
    nFreeze=1;AndroidPublishTouchMode();assert(AndroidPublishedTouchMode()==5);
    nFreeze=0;AndroidPublishTouchMode();assert(AndroidPublishedTouchMode()==6);
    nMapMode=0;AndroidPublishTouchMode();assert(AndroidPublishedTouchMode()==5);
    // Preserve exact old native scaling including diagonals and finite axes >1.
    for (int x=-256;x<=256;++x) for (int y=-256;y<=256;++y) {
        float side=x/113.f,forward=y/119.f;
        ControlInfo game{17,-19,0,0};AndroidMove(side,forward);
        CONTROL_Android_PollDevices(&game);
        assert(game.dx==17+lrintf(side*32767.f));
        assert(game.dz==-19-lrintf(forward*32767.f));
    }
    AndroidMove(.5f,.75f);AndroidMove(NAN,2);AndroidMove(2,INFINITY);
    ControlInfo game{};CONTROL_Android_PollDevices(&game);
    assert(game.dx==lrintf(.5f*32767.f)&&game.dz==-lrintf(.75f*32767.f));
    AndroidPauseGame(1);AndroidPauseGame(0);
    game={};CONTROL_Android_PollDevices(&game);assert(!game.dx&&!game.dz);
    assert(!std::filesystem::exists("touch-test.cfg"));
    assert(!std::filesystem::exists("touch-test.cfg.lock"));
    auto &owner=ExhumedTouchOwner();
    auto initial=owner.snapshot();
    assert(initial.axes.forward==5 && initial.axes.strafe==5 && initial.axes.pitch==5 && initial.axes.yaw==5 && !initial.inverted(false));
    AndroidLook(.125f,-.25f);AndroidLookJoystick(.25f,.5f);game={};CONTROL_Android_PollDevices(&game);
    assert(game.dyaw==lrintf(-.125f*3200.f*2.f)-lrintf(.25f*5000.f*2.f));
    assert(game.dpitch==lrintf(-.25f*3200.f*2.f)+lrintf(.5f*8000.f*2.f));
    using namespace CoreInput;
    assert(owner.setStep(TouchAxis::Forward,16)==TouchEdit::Applied);
    assert(owner.setStep(TouchAxis::Strafe,0)==TouchEdit::Applied);
    assert(owner.setStep(TouchAxis::Pitch,12)==TouchEdit::Applied);
    assert(owner.setStep(TouchAxis::Yaw,4)==TouchEdit::Applied);
    assert(owner.setInvert(TouchInvert::Inverted)==TouchEdit::Applied);
    AndroidMove(.25f,.5f);AndroidLook(.125f,-.25f);game={};CONTROL_Android_PollDevices(&game);
    assert(game.dx==lrintf(.25f*32767.f*(1.f/5.f)));
    assert(game.dz==-lrintf(.5f*32767.f*(9.f/5.f)));
    assert(game.dyaw==lrintf(-.125f*3200.f*2.f*(3.f/5.f))-lrintf(.25f*5000.f*2.f*(3.f/5.f)));
    assert(game.dpitch==lrintf(-.25f*3200.f*2.f*(7.f/5.f)*-1.f)+lrintf(.5f*8000.f*2.f*(7.f/5.f)*-1.f));
    TouchSettingsOwner reloaded;assert(reloaded.open("touch-test.cfg",Settings{})==Load::Ready);
    assert(reloaded.snapshot().axes.forward==9.f&&reloaded.snapshot().inverted(false));
    ExhumedSetTouchMenu(true);ExhumedSetSensitivityPage(true);
    AndroidMenuPointer event;
    finger(SDL_FINGERDOWN,.5f,.4f,7);finger(SDL_FINGERDOWN,.7f,.4f,8);
    finger(SDL_FINGERMOTION,.6f,.4f,8);finger(SDL_FINGERUP,.7f,.4f,8);
    finger(SDL_FINGERMOTION,.6f,.4f,7);finger(SDL_FINGERUP,.7f,.4f,7);
    for(int p=0;p<3;++p){assert(AndroidMenuTakePointer(event)&&event.phase==p);}
    assert(!AndroidMenuTakePointer(event)&&ExhumedReadMenuTap()==-1);
    finger(SDL_FINGERDOWN,.5f,.4f,7);AndroidPauseGame(1);AndroidPauseGame(0);
    finger(SDL_FINGERUP,.7f,.4f,7);
    assert(AndroidMenuTakePointer(event)&&event.phase==3&&!AndroidMenuTakePointer(event));
    ExhumedSetSensitivityPage(false);finger(SDL_FINGERUP,.5f,.4f,7);assert(ExhumedReadMenuTap()>=0);
    ExhumedSetTouchMenu(false);
    puts("PASS Exhumed map gestures, exact movement, touch owner scaling/persistence, primary pointer and cancellation");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    work=Path(tmp)
    for name,data in stubs.items(): (work/name).write_text(data)
    (work/'fixture.cpp').write_text(fixture)
    subprocess.run(['cl','/nologo','/EHsc','/std:c++17','/O2','/I'+str(work),'/I'+str(shared),str(adapter),str(root/'android/app/jni/core_map_gestures.cpp'),str(root/'android/app/jni/core_input.cpp'),str(root/'android/app/jni/core_touch_settings.cpp'),str(root/'android/app/jni/menu_runtime.cpp'),str(work/'fixture.cpp'),'/Fe:test.exe'],cwd=work,check=True)
    subprocess.run([str(work/'test.exe')],cwd=work,check=True)
