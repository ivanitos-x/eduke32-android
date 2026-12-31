"""Compare NBlood actual buttons and legacy demo/network movement against Debug324.
Local SP analog is intentionally different, covered by NBloodTouchMovementTest.
"""
from pathlib import Path
import os
import subprocess
import tempfile

root=Path(__file__).resolve().parents[2]
source=(root/'android/app/jni/nblood_android.cpp').read_text(encoding='utf-8')
controls=(root/'android/app/jni/nblood.cmake').read_text(encoding='utf-8')
assert 'scaleAdjustmentToInterval(touchPitch)' in controls and 'scaleAdjustmentToInterval(gMouseAimingFlipped ? touchPitch : -touchPitch)' not in controls
def extract(signature):
    start=source.index(signature)
    body=source.index('{',start)
    depth=1
    i=body+1
    while depth:
        if source[i]=='{': depth+=1
        if source[i]=='}': depth-=1
        i+=1
    return source[start:i]
prefix=r"""
#include "android_core_input.h"
#include "android_touch_settings.h"
#include "android_touch_input.h"
#include "nblood_touch_move.h"
#include <array>
#include <atomic>
#include <cassert>
#include <cstdio>
#include <random>
#include <thread>
#include <cstdint>
constexpr int NUMGAMEFUNCTIONS=59, gamefunc_Quick_Save=57, gamefunc_Quick_Load=58;
constexpr int gamefunc_Map_Toggle=36, gamefunc_Weapon_Fire=14, gamefunc_Weapon_Special_Fire=15;
constexpr int gamefunc_Crouch=9, gamefunc_Jump=8, gamefunc_Run=11;
constexpr int gamefunc_Strafe_Left=6, gamefunc_Strafe_Right=7, gamefunc_Move_Backward=1, gamefunc_Move_Forward=0;
constexpr int INPUT_MODE_1=1, INPUT_MODE_0=0;
"""
shared=r"""
uint64_t CONTROL_ButtonState=0;
int gInputMode=0,gViewMode=3,gFollowMap=0;
bool gGameStarted=false;
struct { int calls=0,last=-1; void FollowMode(int mode){ ++calls; last=mode; } } gViewMap;
int resets=0;
void AndroidResetMapGestures(){ ++resets; }
float touchPitchSensitivity=5.f,touchYawSensitivity=5.f;
CoreInput::TouchSettingsOwner touchSettings;
int gMouseAimingFlipped=0;
constexpr uint64_t quickSave=uint64_t{1}<<gamefunc_Quick_Save;
constexpr uint64_t quickLoad=uint64_t{1}<<gamefunc_Quick_Load;
constexpr uint64_t quickMask=quickSave|quickLoad;
std::array<unsigned, NUMGAMEFUNCTIONS> actionHolders{};
std::atomic<int> mode{1},moveX{0},moveY{0};
AndroidLookAxis lookYaw,lookPitch;
int menuMode=3;
"""
baseline=r"""
std::atomic<uint64_t> buttons{0},pressed{0};
void action(int number,bool down)
{
    if(number<0||number>=NUMGAMEFUNCTIONS) return;
    if(down&&mode.load()==CoreInput::AutomapTouchMode&&number!=gamefunc_Map_Toggle) return;
    if(!CoreInput::updateHolders(actionHolders[number],down)) return;
    uint64_t const mask=uint64_t{1}<<number;
    if(down){ buttons.fetch_or(mask); pressed.fetch_or(mask); }
    else buttons.fetch_and(~mask);
}
void NBloodAndroidMenuMode(int activeMode)
{
    menuMode=activeMode==8?8:3;
    lookYaw.Reset(); lookPitch.Reset();
    if(activeMode) pressed.fetch_and(~quickMask);
    mode.store(activeMode?menuMode:!gGameStarted?1:gViewMode==4?6:5);
}
int NBloodTakeQuickAction()
{
    auto const pending=pressed.fetch_and(~quickMask);
    return(pending&quickSave)?1:(pending&quickLoad)?2:0;
}
void NBloodAndroidInput(int &yaw,int &pitch)
{
    int const touchMode=gInputMode==INPUT_MODE_1?menuMode:gInputMode==INPUT_MODE_0&&gGameStarted?(gViewMode==4?6:5):1;
    int const previous=mode.exchange(touchMode);
    if(previous==6&&gViewMode!=4)gViewMap.FollowMode(gFollowMap);
    uint64_t const edges=touchMode==5?pressed.fetch_and(quickMask)&~quickMask:pressed.exchange(0);
    if(touchMode==6) CONTROL_ButtonState|=edges&(uint64_t{1}<<gamefunc_Map_Toggle);
    if(touchMode!=5){lookYaw.Reset();lookPitch.Reset();return;}
    constexpr uint64_t continuous=(uint64_t{1}<<gamefunc_Weapon_Fire)|(uint64_t{1}<<gamefunc_Weapon_Special_Fire)
        |(uint64_t{1}<<gamefunc_Crouch)|(uint64_t{1}<<gamefunc_Jump)|(uint64_t{1}<<gamefunc_Run);
    CONTROL_ButtonState|=(buttons.load()&continuous)|edges;
    int const x=moveX.load(),y=moveY.load();
    if(x < -15) CONTROL_ButtonState|=uint64_t{1}<<gamefunc_Strafe_Left;
    if(x > 15) CONTROL_ButtonState|=uint64_t{1}<<gamefunc_Strafe_Right;
    if(y < -15) CONTROL_ButtonState|=uint64_t{1}<<gamefunc_Move_Backward;
    if(y > 15) CONTROL_ButtonState|=uint64_t{1}<<gamefunc_Move_Forward;
    yaw=lookYaw.Read(touchYawSensitivity,AndroidLookAxis::YawScale);
    pitch=lookPitch.Read(touchPitchSensitivity,AndroidLookAxis::PitchScale);
}
void reset()
{
    AndroidResetMapGestures();actionHolders.fill(0);buttons.store(0);pressed.store(0);
    moveX.store(0);moveY.store(0);lookYaw.Reset();lookPitch.Reset();
}
"""
candidate='std::atomic<unsigned> legacyMoveDirections{0};\nbool usesTickMovement(){return false;}\n'+'\n'.join(extract(sig) for sig in (
    'void action(int number, bool down)', 'void NBloodAndroidMenuMode(int activeMode)',
    'int NBloodTakeQuickAction()', 'void NBloodAndroidInput(int &yaw, int &pitch)'))
candidate+='\n'+extract('extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeReset)(JNIEnv *, jclass)').replace('extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeReset)(JNIEnv *, jclass)','void reset()')
fixture=r"""
int main(){
    std::mt19937 rng(325);
    auto compare=[] {
        assert(old::mode.load()==newer::mode.load()); assert(old::menuMode==newer::menuMode);
        assert(old::actionHolders==newer::actionHolders);
        assert(old::buttons.load()==CoreInput::held());
        assert(old::CONTROL_ButtonState==newer::CONTROL_ButtonState);
        assert(old::gViewMap.calls==newer::gViewMap.calls&&old::gViewMap.last==newer::gViewMap.last);
        assert(old::resets==newer::resets);
    };
    old::reset(); newer::reset(); compare();
    for(int i=0;i<200000;++i){
        unsigned n=rng()%9;
        int a=int(rng()%65)-3;
        if(i%7==0)a=gamefunc_Quick_Save;
        if(i%11==0)a=gamefunc_Quick_Load;
        bool down=(rng()%2)!=0;
        switch(n){
        case 0: case 1: case 2:
            old::action(a,down); newer::action(a,down); break;
        case 3: assert(old::NBloodTakeQuickAction()==newer::NBloodTakeQuickAction()); break;
        case 4: {
            int m=(rng()%3==0)?0:(rng()%2==0)?3:8;
            old::NBloodAndroidMenuMode(m); newer::NBloodAndroidMenuMode(m); break;
        }
        case 5:
            old::reset(); newer::reset(); break;
        case 6:
            old::gInputMode=newer::gInputMode=int(rng()%3);
            old::gGameStarted=newer::gGameStarted=(rng()%3!=0);
            old::gViewMode=newer::gViewMode=(rng()%2)?3:4;
            old::gFollowMap=newer::gFollowMap=int(rng()%2);
            break;
        case 7:
            old::moveX.store(a-30);
            old::moveY.store(30-a);
            newer::legacyMoveDirections.store(NBloodTouchMove::legacyDirections((a-30)/100.f,(30-a)/100.f));
            old::lookYaw.AddRelative(a/100.0);newer::lookYaw.AddRelative(a/100.0);
            old::lookPitch.SetStick(a/100.f);newer::lookPitch.SetStick(a/100.f);
            break;
        case 8: {
            int yaw1=42,yaw2=42,pitch1=43,pitch2=43;
            old::CONTROL_ButtonState=newer::CONTROL_ButtonState=rng();
            newer::gMouseAimingFlipped=(i&1);
            old::NBloodAndroidInput(yaw1,pitch1);newer::NBloodAndroidInput(yaw2,pitch2);
            // 337 moves the original native consumer inversion into the touch adapter.
            // Preserve the old raw comparison when flipped, otherwise compare the
            // old effective touch pitch. Non-game sentinels remain untouched.
            int const oldEffective=old::mode.load()==5&&!newer::gMouseAimingFlipped?-pitch1:pitch1;
            assert(yaw1==yaw2&&oldEffective==pitch2);break;
        }}
        compare();
    }
    // Native local-key consumer and simulation consumer may run concurrently.
    // Independent disjoint masks must consume each set exactly once.
    CoreInput::reset();
    for(unsigned i=0;i<2000;++i){
        CoreInput::button(gamefunc_Quick_Save,true);
        CoreInput::button(gamefunc_Quick_Save,false);
        CoreInput::button(gamefunc_Map_Toggle,true);
        CoreInput::button(gamefunc_Map_Toggle,false);
        uint64_t quick=0,other=0;
        std::thread t1([&]{quick=CoreInput::consumePressed(newer::quickMask);});
        std::thread t2([&]{other=CoreInput::consumePressed(~newer::quickMask);});
        t1.join();t2.join();
        assert(quick==newer::quickSave&&other==(uint64_t{1}<<gamefunc_Map_Toggle));
        assert(CoreInput::consumePressed()==0&&CoreInput::held()==0);
    }
    // NBlood button reset must not consume the independent common movement/look axes.
    CoreInput::move(.5f,.25f); CoreInput::look(.01f,.02f,false);
    CoreInput::button(63,true); CoreInput::resetButtons();
    float x=0,y=0; CoreInput::movement(&x,&y);
    auto frame=CoreInput::poll(5,5,1);
    assert(x>.49f&&x<.51f&&y>.24f&&y<.26f);
    assert(frame.yaw==-16&&frame.pitch==32&&frame.held==0&&frame.pressed==0);
    std::puts("PASS 200000 real adapter transitions, 4000 disjoint masked consumers, independent axis reset parity");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    work=Path(tmp)
    (work/'test.cpp').write_text(prefix+'namespace old {\n'+shared+baseline+'}\nnamespace newer {\n'+shared+candidate+'}\n'+fixture)
    inc=root/'source/build/include'
    core=root/'android/app/jni/core_input.cpp'
    owner=root/'android/app/jni/core_touch_settings.cpp'
    if os.name=='nt':
        cmd=['cl','/nologo','/EHsc','/std:c++17','/O2','/I'+str(inc),'/I'+str(root/'android/app/jni'),str(core),str(owner),str(work/'test.cpp'),'/Fe:test.exe']
        exe=work/'test.exe'
    else:
        cmd=['c++','-std=c++17','-O2','-pthread','-I'+str(inc),'-I'+str(root/'android/app/jni'),str(core),str(owner),str(work/'test.cpp'),'-o','test']
        exe=work/'test'
    subprocess.run(cmd,cwd=work,check=True)
    subprocess.run([str(exe)],cwd=work,check=True)
