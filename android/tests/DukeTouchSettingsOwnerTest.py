"""Exercise actual Duke touch menu/config/input adapter against the shared settings owner."""
from pathlib import Path
import os,subprocess,tempfile
root=Path(__file__).resolve().parents[2];duke=root/'source/duke3d/src'
config=(duke/'config.cpp').read_text();menu=(duke/'menus.cpp').read_text();inputsrc=(duke/'in_android.cpp').read_text();osd=(duke/'osdcmds.cpp').read_text()
def extract(source,sig):
    a=source.rindex(sig);b=source.index('{',a);depth=1;i=b+1
    while depth:
        if source[i]=='{':depth+=1
        if source[i]=='}':depth-=1
        i+=1
    return source[a:i]
start=config.index('namespace {\nCoreInput::TouchSettingsOwner touchSettingsOwner;');end=config.index('\n#endif\n\nvoid CONFIG_WriteSetup',start);config_block=config[start:end]
menu_block='\n'.join(extract(menu,s) for s in ('static int AndroidTouchSensitivityAxis(', 'static void Menu_RunInput_EntryRangeFloat_MovementVerify(', 'static void Menu_RunInput_EntryRangeFloat_MovementArbitrary(', 'static void Menu_RunInput_EntryRangeFloat_Movement(MenuEntry_t'))
move=extract(inputsrc,'void AndroidMovement(');poll=extract(inputsrc,'void CONTROL_Android_PollDevices(')
start=osd.index('    if(!Bstrcasecmp(parm->name,"touch_sens_move_x"))');end=osd.index('\n#endif',start);console='int console(char const*name){struct {char const*name;} p{name},*parm=&p;int r=0;\n'+osd[start:end].replace('Bstrcasecmp','std::strcmp')+'\nreturn -1;}'
assert 'CONFIG_SaveAndroidTouchSettings' not in config and 'CONFIG_SaveAndroidTouchSettings' not in menu
assert 'droidinput.invertLook==newOption||CONFIG_SetAndroidTouchInvert(newOption!=0)' in menu
prefix=r'''
#include "android_touch_settings.h"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#define __ANDROID__ 1
#define LOG_F(...) ((void)0)
#define fallthrough__ [[fallthrough]]
struct DInput {float pitch_sens=5,yaw_sens=5,forward_sens=5,strafe_sens=5;int invertLook=0;uint64_t functionHeld=0,functionSticky=0;} droidinput;
struct ControlInfo {int dx=7,dz=8,dpitch=9,dyaw=10,mousex=11,mousey=12;};
uint64_t CONTROL_ButtonState=0;
constexpr int EnforceIntervals=1;
struct MenuRangeFloat_t {float*variable;float min=1,max=9;int steps=17,flags=EnforceIntervals;};
struct MenuEntry_t {};
MenuRangeFloat_t MEO_TOUCHSETUP_SENSITIVITY_MOVE{&droidinput.forward_sens},MEO_TOUCHSETUP_SENSITIVITY_STRAFE{&droidinput.strafe_sens},MEO_TOUCHSETUP_SENSITIVITY_LOOK{&droidinput.pitch_sens},MEO_TOUCHSETUP_SENSITIVITY_TURN{&droidinput.yaw_sens};
enum MenuMovement_t {MM_Left,MM_Right,MM_AllTheWayLeft,MM_AllTheWayRight};
bool AndroidMouseSensitivityRow(MenuRangeFloat_t const*){return false;}
namespace AndroidMouseSensitivity {float snap(float a,float,float){return a;}float step(float a,float,float,int){return a;}}
int Menu_EntryRangeFloatModify(MenuEntry_t*,float){return 0;}void Menu_EntryRangeFloatDidModify(MenuEntry_t*){}
'''
fixture=r'''
namespace fs=std::filesystem;
std::string read(std::string const&p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv){
    assert(argc==2);std::string path=argv[1],lock=path+".lock";
#ifdef _WIN32
    _putenv_s("EDUKE32_TOUCH_SETTINGS",path.c_str());
#else
    setenv("EDUKE32_TOUCH_SETTINGS",path.c_str(),1);
#endif
    assert(!fs::exists(path));droidinput.pitch_sens=5.23f;assert(console("touch_sens_look_y")==0&&droidinput.pitch_sens==5.23f);
    droidinput.yaw_sens=6.28f;droidinput.invertLook=1;CONFIG_LoadAndroidTouchSettings();
    assert(!fs::exists(path)&&!fs::exists(lock)&&droidinput.pitch_sens==5.23f&&droidinput.yaw_sens==6.28f&&!droidinput.invertLook);
    MenuEntry_t entry;
    // Actual directional menu step from off-grid: only selected row migrates.
    Menu_RunInput_EntryRangeFloat_Movement(&entry,&MEO_TOUCHSETUP_SENSITIVITY_LOOK,MM_Right);
    assert(droidinput.pitch_sens==5.5f&&droidinput.yaw_sens==6.28f&&fs::exists(path));
    auto before=read(path);
    for(int i=0;i<20;++i)Menu_RunInput_EntryRangeFloat_MovementVerify(&entry,&MEO_TOUCHSETUP_SENSITIVITY_LOOK,5.5f);
    assert(read(path)==before&&droidinput.pitch_sens==5.5f);
    Menu_RunInput_EntryRangeFloat_MovementArbitrary(&entry,&MEO_TOUCHSETUP_SENSITIVITY_MOVE,2.25f);
    Menu_RunInput_EntryRangeFloat_MovementVerify(&entry,&MEO_TOUCHSETUP_SENSITIVITY_STRAFE,7.5f);
    assert(droidinput.forward_sens==2.5f&&droidinput.strafe_sens==7.5f);
    CoreInput::move(.4f,.4f);float x=0,y=0,rawx=0,rawy=0;CoreInput::movement(&rawx,&rawy);AndroidMovement(&x,&y);
    assert(x==rawx*1.5f&&y==rawy*.5f);
    assert(CONFIG_SetAndroidTouchInvert(true));assert(droidinput.invertLook&&read(path).find("touch-invert-v1 1")!=std::string::npos);
    ControlInfo info;CoreInput::reset();CoreInput::look(0,.1f,false);CONTROL_Android_PollDevices(&info);
    assert(info.dpitch==-176&&info.mousex==11&&info.mousey==12); // .1*1600*5.5/5, touch only.
    assert(CONFIG_SetAndroidTouchInvert(false));CoreInput::look(0,.1f,false);CONTROL_Android_PollDevices(&info);assert(info.dpitch==176&&info.mousex==11&&info.mousey==12);
    droidinput.yaw_sens=4.24f;console("touch_sens_look_x");assert(droidinput.yaw_sens==4.f);
    // Existing shared file dominates fallback, and failed edits restore UI mirrors.
    droidinput.pitch_sens=2;droidinput.forward_sens=9;CONFIG_LoadAndroidTouchSettings();assert(droidinput.pitch_sens==5.5f&&droidinput.forward_sens==2.5f);
    before=read(path);assert(fs::remove(lock));assert(fs::create_directory(lock));
    Menu_RunInput_EntryRangeFloat_Movement(&entry,&MEO_TOUCHSETUP_SENSITIVITY_MOVE,MM_Right);assert(droidinput.forward_sens==2.5f&&read(path)==before);
    droidinput.forward_sens=8.8f;console("touch_sens_move_x");assert(droidinput.forward_sens==2.5f&&read(path)==before);
    assert(!CONFIG_SetAndroidTouchInvert(true)&&!droidinput.invertLook);
    assert(fs::remove(lock));assert(fs::remove(path));
    puts("PASS actual Duke menu/console/owner routing, off-grid migration, no repeated drag write, analog gains, touch-only inversion, failure rollback");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp);cpp=d/'proof.cpp';cpp.write_text(prefix+config_block+'\n'+menu_block+'\n'+move+'\n'+poll+'\n'+console+'\n'+fixture)
    inc=root/'source/build/include';core=root/'android/app/jni/core_input.cpp';owner=root/'android/app/jni/core_touch_settings.cpp'
    if os.name=='nt':cmd=['cl','/nologo','/EHsc','/std:c++17','/O2','/I'+str(inc),str(core),str(owner),str(cpp),'/Fe:proof.exe'];exe=d/'proof.exe'
    else:cmd=['c++','-std=c++17','-O2','-pthread','-I'+str(inc),str(core),str(owner),str(cpp),'-o','proof'];exe=d/'proof'
    subprocess.run(cmd,cwd=d,check=True);subprocess.run([str(exe),str(d/'touch.cfg')],cwd=d,check=True)
