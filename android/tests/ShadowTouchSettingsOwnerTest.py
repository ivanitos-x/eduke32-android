"""Compile the actual SW owner bindings and game-thread poll against the common owner."""
from pathlib import Path
import re, subprocess, tempfile
root=Path(__file__).resolve().parents[2]
jni=root/'android/app/jni'
code=(jni/'sw_android.cpp').read_text()
menu=(root/'source/sw/src/menus.cpp').read_text()
def grab(name):
    match=re.search(r'(?:float|void|bool) '+name+r'\([^\n]*\)\n\{.*?\n\}',code,re.S)
    assert match,name
    return match.group()
assert 'touchSettings.open(getenv("EDUKE32_TOUCH_SETTINGS"), CoreInput::Settings{});' in code
assert 'CoreInput::writeSettings' not in code
assert 'case SW_OPT_INVERT: SW_ToggleMenuTouchInvert();return true;' in menu
assert 'case SW_OPT_INVERT:return SW_MenuTouchInverted()?"ON":"OFF";' in menu
assert 'SW_SetMenuSensitivityStep(tag-SW_OPT_RUN,clamp(step,0,range.maxStep));' in menu
assert 'CoreInput::TouchSliderSteps-1' in menu
pre=r"""
#include "android_touch_settings.h"
#include <cassert>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <iterator>
struct { bool MouseInvert=false; } gs;
CoreInput::TouchSettingsOwner touchSettings;
bool PedanticMode=true;
double elapsedInputTicks=0;
int synctics=3;
struct ControlInfo { int dx,dz,dyaw,dpitch; };
uint64_t CONTROL_ButtonState;
template<class T> T clamp(T value,T low,T high) { return std::clamp(value,low,high); }
"""
fixture=r"""
std::string read(char const *path) {
    std::ifstream file(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(file),{}};
}
int main() {
    char const *path="touch-settings.txt";
    { std::ofstream out(path); out<<"5.25 6.75 7.125 3.875\n"; }
    auto original=read(path);
    auto stamp=std::filesystem::last_write_time(path);
    assert(touchSettings.open(path,CoreInput::Settings{})==CoreInput::Load::Ready);
    for(int i=0;i<120;++i) {
        assert(SW_MenuSensitivity(0,0)==7.125f&&SW_MenuSensitivity(1,0)==3.875f);
        assert(SW_MenuSensitivity(2,0)==5.25f&&SW_MenuSensitivity(3,0)==6.75f);
        assert(!SW_MenuTouchInverted());
    }
    assert(read(path)==original&&std::filesystem::last_write_time(path)==stamp);
    gs.MouseInvert=true; assert(SW_MenuTouchInverted());
    // Explicit touch inversion is independent from native physical-mouse configuration.
    SW_ToggleMenuTouchInvert(); assert(!SW_MenuTouchInverted()&&gs.MouseInvert);
    assert(read(path).find("touch-invert-v1 0")!=std::string::npos);
    gs.MouseInvert=false; assert(!SW_MenuTouchInverted());
    SW_ToggleMenuTouchInvert(); assert(SW_MenuTouchInverted()&&!gs.MouseInvert);
    // One absolute slider edit per change. Unchanged draw/drag never rewrites.
    for(int axis=0;axis<4;++axis) {
        for(int i=0;i<17;++i) {
            SW_SetMenuSensitivityStep(axis,i);
            assert(SW_MenuSensitivity(axis,0)==1.f+.5f*i);
            auto t=std::filesystem::last_write_time(path);
            SW_SetMenuSensitivityStep(axis,i);
            assert(std::filesystem::last_write_time(path)==t);
        }
        assert(SW_MenuSensitivity(axis,1)==9.f);
        for(int i=16;i>0;--i) assert(SW_MenuSensitivity(axis,-1)==.5f*(i-1)+1.f);
        assert(SW_MenuSensitivity(axis,-1)==1.f);
    }
    assert(SW_MenuSensitivity(-1,1)==5.f&&SW_MenuSensitivity(4,-1)==5.f);
    SW_SetMenuSensitivityStep(0,10);SW_SetMenuSensitivityStep(1,5);
    SW_SetMenuSensitivityStep(2,8);SW_SetMenuSensitivityStep(3,8);
    auto v=touchSettings.snapshot().axes;
    for(int x=-64;x<=64;++x)for(int y=-64;y<=64;++y) {
        CoreInput::move(x/64.f,y/64.f);
        float side,forward; CoreInput::movement(&side,&forward);
        ControlInfo info{};CONTROL_Android_PollDevices(&info);
        assert(info.dx==lrintf(clamp(side*v.strafe/5.f,-1.f,1.f)*32767.f));
        assert(info.dz==-lrintf(clamp(forward*v.forward/5.f,-1.f,1.f)*32767.f));
    }
    CoreInput::reset();CoreInput::look(0.f,.25f,false);
    auto expected=CoreInput::poll(v.pitch,v.yaw,1.f).pitch;
    CoreInput::reset();CoreInput::look(0.f,.25f,false);
    ControlInfo info{};CONTROL_Android_PollDevices(&info);
    assert(info.dpitch==-expected&&expected!=0);
    SW_ToggleMenuTouchInvert();CoreInput::reset();CoreInput::look(0.f,.25f,false);
    CONTROL_Android_PollDevices(&info);assert(info.dpitch==expected&&!gs.MouseInvert);
    puts("PASS SW owner bindings: 68 absolute positions, steps, no draw/redundant writes, physical inversion independent, 16641 native movement pairs and pitch");
}
"""
with tempfile.TemporaryDirectory(prefix='sw-touch-owner-') as tmp:
    d=Path(tmp); f=d/'proof.cpp'
    f.write_text(pre+'\n'+'\n'.join(grab(n) for n in ['SW_MenuSensitivity','SW_SetMenuSensitivityStep','SW_MenuTouchInverted','SW_ToggleMenuTouchInvert','CONTROL_Android_PollDevices'])+'\n'+fixture)
    cmd=['cl','/nologo','/EHsc','/std:c++17','/O2','/I'+str(root/'source/build/include'),str(f),str(jni/'core_input.cpp'),str(jni/'core_touch_settings.cpp'),'/Fe:proof.exe']
    subprocess.run(cmd,cwd=d,check=True)
    subprocess.run([str(d/'proof.exe')],cwd=d,check=True)
