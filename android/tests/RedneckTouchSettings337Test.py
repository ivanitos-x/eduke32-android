"""Run exact RR334 and generated337 native touch polls on synthetic input and real owner files."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'android'));import legacy_redneck_touch_source as gen
android=root/'android';ref=Path(sys.argv[1]);prereq=Path(sys.argv[2]) if len(sys.argv)>2 else root
old=gen.input_source(android,subprocess.check_output(['git','show','0122fd630:android/migration-0.12/redneck-shared-input.cpp'],cwd=root)).decode();new=gen.input_source(android).decode();menu=gen.legacy_menu_source(ref,'redneck',android).decode();cfg=gen.config_source(ref,android).decode()
assert gen.sha(old.encode())==gen.ARCHIVE_INPUT and gen.sha(new.encode())==gen.INPUT
assert cfg.count('RedneckTouchSettings::open(')==2 and 'SCRIPT_PutDouble(ud.config.scripthandle, "Android Touch", "LookSensitivity", droidinput.pitch_sens, FALSE);' in cfg
assert 'RedneckTouchSettings::setStep(axis,CoreInput::touchSliderIndex(newValue))?0:-1;' in menu and 'RedneckTouchSettings::setInvert(newOption!=0)?0:-1;' in menu
assert 'case MM_Left: RedneckTouchSettings::step(axis,-1); break;' in menu and 'case MM_Right: RedneckTouchSettings::step(axis,1); break;' in menu
# The actual scoped menu callbacks do not write when merely displaying/opening a page.
assert menu.count('RedneckTouchSettings::')==6

def poll(s):
 a=s.index('void CONTROL_Android_PollDevices(ControlInfo *info)');b=s.index('\n}',a)+2;return s[a:b]
a=new.index('namespace {\nCoreInput::TouchSettingsOwner touchSettings;');b=new.index('// The Android UI and the SDL game loop',a);owner=new[a:b]
pre=r'''
#include "android_touch_settings.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <filesystem>
#include <random>
using std::clamp;
#define ANDROIDLOOKFACTOR 1600
#define ANDROIDPITCHFACTORJOYSTICK 2000
#define ANDROIDYAWFACTORJOYSTICK 4000
struct ControlInfo {int32_t dx=0,dz=0,dpitch=0,dyaw=0;};
struct Droid {double pitch=0,yaw=0,pitch_joystick=0,yaw_joystick=0;float pitch_sens=5,yaw_sens=5,forward_sens=5,strafe_sens=5;int32_t invertLook=0;uint64_t functionHeld=0,functionSticky=0;};
'''
state=r'''
Droid droidinput; CoreInput::ButtonMailbox androidButtons;
std::atomic<unsigned> levelTransitionDepth{0};std::atomic<bool> waitingForLevelFrame{false},androidLookResetPending{false};
std::atomic<double> androidPendingPitch{0},androidPendingYaw{0},lookPitchJoystickTarget{0},lookYawJoystickTarget{0};
uint64_t CONTROL_ButtonState=0;float rawSide=0,rawForward=0;
void AndroidMovement(float *side,float *forward){*side=rawSide;*forward=rawForward;}
'''
main=r'''
int main(int argc,char **argv){assert(argc==2);const char* path=argv[1];_putenv_s("EDUKE32_TOUCH_SETTINGS",path);std::filesystem::remove(path);
 New::RedneckTouchSettings::open(5,5);assert(!std::filesystem::exists(path));std::mt19937 rng(337);std::uniform_real_distribution<float> u(-1.f,1.f);
 for(int i=0;i<20000;++i){float side=u(rng),forward=u(rng),pitch=u(rng),yaw=u(rng),stickx=u(rng),sticky=u(rng);bool gate=i%17==0,reset=i%13==0;
 #define SET(NS) NS::rawSide=side;NS::rawForward=forward;NS::androidPendingPitch=pitch;NS::androidPendingYaw=yaw;NS::lookPitchJoystickTarget=stickx;NS::lookYawJoystickTarget=sticky;NS::levelTransitionDepth=gate;NS::androidLookResetPending=reset;NS::androidButtons.button(i%62,(i&1)!=0)
 SET(Old);SET(New);ControlInfo a{},b{};Old::CONTROL_Android_PollDevices(&a);New::CONTROL_Android_PollDevices(&b);assert(!memcmp(&a,&b,sizeof(a)));assert(Old::droidinput.pitch_joystick==New::droidinput.pitch_joystick&&Old::droidinput.yaw_joystick==New::droidinput.yaw_joystick&&Old::CONTROL_ButtonState==New::CONTROL_ButtonState);
 #undef SET
 }
 assert(!std::filesystem::exists(path));
 auto put=[&](const char *v){auto*f=fopen(path,"wb");assert(f);fputs(v,f);fclose(f);};
 put("7.25 3.75 8 2\ntouch-invert-v1 1\n");New::RedneckTouchSettings::open(9,9);auto x=New::touchSettings.snapshot();assert(x.axes.pitch==7.25f&&x.axes.yaw==3.75f&&x.axes.forward==8.f&&x.axes.strafe==2.f&&x.inverted(false));assert(New::droidinput.pitch_sens==7.25f&&New::droidinput.yaw_sens==3.75f&&New::droidinput.invertLook==1);
 Old::levelTransitionDepth=New::levelTransitionDepth=0;Old::androidLookResetPending=New::androidLookResetPending=true;Old::droidinput.pitch_sens=7.25f;Old::droidinput.yaw_sens=3.75f;Old::rawSide=New::rawSide=.5f;Old::rawForward=New::rawForward=.25f;Old::androidPendingPitch=New::androidPendingPitch=.25;Old::androidPendingYaw=New::androidPendingYaw=.25;Old::lookPitchJoystickTarget=New::lookPitchJoystickTarget=.25;Old::lookYawJoystickTarget=New::lookYawJoystickTarget=.25;ControlInfo a{},b{};Old::CONTROL_Android_PollDevices(&a);New::CONTROL_Android_PollDevices(&b);assert(b.dpitch==-a.dpitch&&b.dyaw==a.dyaw);assert(b.dx==lrintf(.2f*32767.f)&&b.dz==lrintf(-.4f*32767.f));
 assert(New::RedneckTouchSettings::setStep(CoreInput::TouchAxis::Pitch,12));assert(New::droidinput.pitch_sens==7.f);assert(New::RedneckTouchSettings::step(CoreInput::TouchAxis::Yaw,+1));assert(New::droidinput.yaw_sens==4.5f);assert(New::RedneckTouchSettings::setInvert(false));assert(New::droidinput.invertLook==0);New::RedneckTouchSettings::open(1,1);x=New::touchSettings.snapshot();assert(x.axes.pitch==7.f&&x.axes.yaw==4.5f&&x.axes.forward==8.f&&x.axes.strafe==2.f&&!x.inverted(true));
 put("malformed\n");New::RedneckTouchSettings::open(2.25f,8.75f);assert(New::droidinput.pitch_sens==2.25f&&New::droidinput.yaw_sens==8.75f&&!New::droidinput.invertLook);assert(!New::RedneckTouchSettings::setStep(CoreInput::TouchAxis::Pitch,8));assert(New::droidinput.pitch_sens==2.25f);auto*f=fopen(path,"r");char buf[30]{};fgets(buf,sizeof(buf),f);fclose(f);assert(!strcmp(buf,"malformed\n"));
 puts("PASS 20000 exact default RR poll traces; valid shared off-grid precedence, independent invert, movement gain, live edits/reopen, invalid file rejection, no writes on open/poll");
}
'''
with tempfile.TemporaryDirectory(dir=Path.cwd(),prefix='rr-touch-') as folder:
 d=Path(folder);cpp=d/'proof.cpp';cpp.write_text(pre+'\nnamespace Old {\n'+state+poll(old)+'\n}\nnamespace New {\n'+state+owner+poll(new)+'\n}\n'+main);exe=d/'proof.exe';inc=prereq/'source/build/include';src=root/'android/app/jni';subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/O2','/I'+str(inc),'/I'+str(root/'source/build/include'),str(cpp),str(src/'core_touch_settings.cpp'),str(src/'core_input.cpp'),'/Fe:'+str(exe)],cwd=d,check=True);subprocess.run([str(exe),str(d/'android-touch.cfg')],check=True)
