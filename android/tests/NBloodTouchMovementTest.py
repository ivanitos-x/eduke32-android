"""Exercise actual NBlood adapter and generated FIFO hook against the common mailbox."""
from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[2]
source=(root/'android/app/jni/nblood_android.cpp').read_text()
cmake=(root/'android/app/jni/nblood.cmake').read_text()
def extract(signature):
    start=source.index(signature); body=source.index('{',start); depth=1; i=body+1
    while depth:
        if source[i]=='{': depth+=1
        if source[i]=='}': depth-=1
        i+=1
    return source[start:i]
hook=cmake.split('string(REPLACE "${tick_input_old}" [=[')[1].split(']=] source_contents')[0]
assert hook.count('netGetInput();')==1 and 'nativeForward' in hook and 'nativeStrafe' in hook
prefix=r'''
#include "android_core_input.h"
#include "android_touch_settings.h"
#include "nblood_touch_move.h"
#include <cassert>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>
#define NOONE_EXTENSIONS 1
constexpr int kGameTypeSinglePlayer=0, INPUT_MODE_0=0;
constexpr unsigned kInputDisableAll=1;
struct XSPRITE { unsigned sysData1=0; };
struct SPRITE { bool camera=false; };
struct Player { XSPRITE *pXSprite; SPRITE *pSprite; int nPlayer; };
XSPRITE xs, cameraXs; SPRITE sprite;
Player gPlayer[]={{&xs,&sprite,0}};
Player local{&cameraXs,&sprite,0}, *gMe=&local;
bool isCameraSprite(SPRITE *p){return p->camera;}
int numplayers=1, gInputMode=0, gViewMode=3;
struct { int nGameType=0; } gGameOptions;
struct { bool at0=false,at1=false; } gDemo;
bool gGameStarted=true,gPaused=false,gModernMap=false;
CoreInput::TouchSettingsOwner touchSettings;
std::atomic<int> mode{5};
std::atomic<unsigned> legacyMoveDirections{0};
struct GINPUT { struct { bool run=false; } syncFlags; int16_t forward=0,strafe=0; int untouched=71; } gNetInput;
std::vector<GINPUT> fifo;
void netGetInput(){fifo.push_back(gNetInput);}
'''
adapter='\n'.join(extract(sig) for sig in ('bool usesTickMovement()', 'void NBloodAndroidApplyTickMovement(GINPUT &input)'))
adapter+='\n'+extract('extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeMove)(JNIEnv *, jclass, jfloat x, jfloat y)').replace('extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeMove)(JNIEnv *, jclass, jfloat x, jfloat y)','void move(float x,float y)')
fixture=r'''
void tick() {
'''+hook+r'''
}
void verify(int f,int s){ auto x=fifo.back(); assert(x.forward==f && x.strafe==s && x.untouched==71); }
int main(){
    // Actual JNI publication, including neutral after release during a multi-tick catchup.
    move(.5f,.25f); tick(); verify(256,-512); tick(); verify(256,-512);
    move(0,0); tick(); verify(0,0); tick(); verify(0,0);
    assert(gNetInput.forward==0&&gNetInput.strafe==0);
    gNetInput.syncFlags.run=true; move(1,1); tick(); verify(1448,-1448);
    assert(gNetInput.forward==0&&gNetInput.strafe==0);
    move(.1f,0); tick(); verify(0,-205); move(0,0);tick();verify(0,0);
    move(-1,0);tick();verify(0,2048);move(0,-1);tick();verify(-2048,0);
    gNetInput.syncFlags.run=false;move(0,1);tick();verify(1024,0);
    move(0,.5f);tick();verify(512,0);move(0,.25f);tick();verify(256,0);
    for(int heldTicks:{1,2,5}) {
        fifo.clear();move(0,-.5f);for(int i=0;i<heldTicks;++i){tick();verify(-512,0);}
        move(0,0);for(int i=0;i<5;++i){tick();verify(0,0);}
        // Prediction and replay receive the immutable actual FIFO samples.
        for(int i=0;i<heldTicks+5;++i) assert(fifo[i].forward==(i<heldTicks?-512:0));
    }
    gNetInput.syncFlags.run=true;
    // Native input stays independent: zero stick leaves entire base sample unchanged.
    gNetInput.forward=100;gNetInput.strafe=-50;tick();verify(100,-50);
    move(0,.25f);tick();verify(612,-50);assert(gNetInput.forward==100&&gNetInput.strafe==-50);
    move(1,1);gNetInput.forward=1500;gNetInput.strafe=-1500;tick();verify(2048,-2048);
    gNetInput.forward=100;gNetInput.strafe=-50;move(.5f,.5f);
    gDemo.at0=true;tick();verify(100,-50);gDemo.at0=false;
    gDemo.at1=true;tick();verify(100,-50);gDemo.at1=false;
    gGameOptions.nGameType=1;tick();verify(100,-50);gGameOptions.nGameType=0;
    numplayers=2;tick();verify(100,-50);numplayers=1;
    gPaused=true;tick();verify(100,-50);gPaused=false;
    gGameStarted=false;tick();verify(100,-50);gGameStarted=true;
    gInputMode=1;tick();verify(100,-50);gInputMode=0;
    mode.store(3);tick();verify(100,-50);mode.store(5);
    gViewMode=4;tick();verify(100,-50);gViewMode=3;
    gModernMap=true;cameraXs.sysData1=kInputDisableAll;tick();verify(100,-50);
    sprite.camera=true;tick();verify(1124,-1074);xs.sysData1=kInputDisableAll;tick();verify(100,-50);
    gModernMap=false;tick();verify(1124,-1074);
    // Map-only motion must be discarded at publication, as before.
    mode.store(CoreInput::AutomapTouchMode);move(1,1);mode.store(5);tick();verify(100,-50);
    gNetInput.forward=0;gNetInput.strafe=0;gNetInput.syncFlags.run=false;
    // At 30 native ticks per second, frame/poll variation makes no change to held input.
    for (int frames:{15,30,60,90,120,240}) {
        fifo.clear();int elapsed=0;
        for(int frame=0;frame<frames;frame++){
            move(.3f,.4f); // repeated UI event must not accumulate.
            while(elapsed*frames < (frame+1)*30){tick();++elapsed;}
        }
        assert(fifo.size()==30);
        for(auto const& x:fifo) assert(x.forward==410&&x.strafe==-307);
    }
    // Exact old fallback threshold including neighboring float values and all quadrants.
    std::mt19937 rng(335);std::uniform_real_distribution<float> d(-1,1);
    auto old=[](float x,float y){auto a=std::lround(x*100),b=std::lround(y*100);
        return unsigned((a < -15 ? 1 : 0)|(a > 15 ? 2 : 0)|(b < -15 ? 4 : 0)|(b > 15 ? 8 : 0));};
    for(int i=0;i<200000;i++){float x=d(rng),y=d(rng);move(x,y);assert(legacyMoveDirections.load()==old(x,y));}
    for(float x:{-.155f,.155f,std::nextafter(-.155f,0.f),std::nextafter(.155f,0.f),std::nextafter(-.155f,-1.f),std::nextafter(.155f,1.f)})
        for(float y:{-.155f,.155f,0.f}) {move(x,y);assert(legacyMoveDirections.load()==old(x,y));}
    puts("PASS actual JNI publication, FIFO per-tick catchup/neutral/partial/radial, six FPS schedules, native gates, exact legacy thresholds (200018)");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp); cpp=d/'proof.cpp'; cpp.write_text(prefix+adapter+fixture)
    includes=[root/'source/build/include',root/'android/app/jni'];core=root/'android/app/jni/core_input.cpp';owner=root/'android/app/jni/core_touch_settings.cpp'
    if os.name=='nt': cmd=['cl','/nologo','/EHsc','/std:c++17','/O2',*[f'/I{x}' for x in includes],str(core),str(owner),str(cpp),'/Fe:proof.exe'];exe=d/'proof.exe'
    else: cmd=['c++','-std=c++17','-O2','-pthread',*[f'-I{x}' for x in includes],str(core),str(owner),str(cpp),'-o','proof'];exe=d/'proof'
    subprocess.run(cmd,cwd=d,check=True);subprocess.run([str(exe)],cwd=d,check=True)
