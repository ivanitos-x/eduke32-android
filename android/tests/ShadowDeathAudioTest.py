"""Compile VoidSW's actual Android menu logic with host substitutes for disk and keys.
Run with CLAP Python and the Windows NDK LLVM bin directory as the argument.
"""
from pathlib import Path
import ctypes, _ctypes, subprocess, sys, tempfile
from clap.logs import analyze

root=Path(__file__).resolve().parents[2]
llvm=Path(sys.argv[1])
sw=root/'source/sw/src'
menus=(sw/'menus.cpp').read_text()
cfg=(sw/'config.cpp').read_text()
def section(text, start, end):
    i=text.index(start)
    return text[i:text.index(end,i)]
read=section(cfg,'    if (!SCRIPT_GetNumber(scripthandle, "Sound Setup", "FXVolume"', '#else')
write=section(cfg,'    SCRIPT_PutNumber(scripthandle, "Sound Setup", "FXVolume"', '    dummy = gs.FlipStereo')
sliders=section(menus,'    slidersettings[sldr_sndfxvolume] = (gs.', '#else')
src="""
#include "android_death_prompt.h"
#define FALSE 0
#define ARRAY_SIZE(a) (sizeof(a)/sizeof(a[0]))
#define TEST(x,m) ((x)&(m))
#define BUTTON(x) false
#define KEY_PRESSED(x) (key==x)
#define CONTROL_ClearButton(x)
enum {KEYSC_ENTER=1,KEYSC_SPACE,KEYSC_ESC,PF_DEAD=1};
struct P { int Flags; } Player[1];
using PLAYERp=P*;
int key,CommEnabled,numplayers=1,DemoMode,DemoPlaying,InMenuLevel,ExitLevel,myconnectindex;
int UsingMenus,ConPanel,ReloadPrompt,QuickLoadNum,loaded,exited,resumed,valid;
char SaveGameDescr[10][80];
void LoadGameDescr(int,char *p){*p=valid?'A':0;}
bool DoQuickLoad(){++loaded; return valid==1;}
void ExitMenus(){++exited;}
void ResumeAction(){++resumed;}
void KB_ClearKeysDown(){key=0;}
""" + section(menus,'static bool deathRestart;', 'void SW_DrawDeath()') + """
int scripthandle,fx,music;
struct { int SoundVolume, MusicVolume; } gs;
int clamp(int v,int a,int b){return v<a?a:v>b?b:v;}
int SCRIPT_GetNumber(int,const char*,const char *k,int *d){
    int value=*k=='F'?fx:music;
    if(value==-1)return 1;
    *d=value;return 0;
}
void SCRIPT_PutNumber(int,const char*,const char *k,int v,int,int){(*k=='F'?fx:music)=v;}
void readSettings(){
    gs.SoundVolume=192; gs.MusicVolume=128;
    int dummy;
""" + read + """
}
void writeSettings(){
""" + write + """
}
enum {sldr_sndfxvolume,sldr_musicvolume,SLDR_SNDFXVOLMAX=16,SLDR_MUSICVOLMAX=16};
int slidersettings[2];
#define CHECK(x) if(!(x))return __LINE__
extern "C" __declspec(dllexport) int test(){
    for(int a=-1;a<=256;++a)for(int b=-1;b<=256;++b){
        fx=a;music=b;
        readSettings();
        int x=a==-1?192:clamp(a,0,255),y=b==-1?128:clamp(b,0,255);
        CHECK(gs.SoundVolume==x && gs.MusicVolume==y);
        writeSettings();readSettings();
        CHECK(gs.SoundVolume==x && gs.MusicVolume==y);
""" + sliders + """
        CHECK(slidersettings[0]<=15 && slidersettings[1]<=15);
        for(int offset=0;offset<16;offset++){
""" + '\n'.join(l for l in menus.splitlines() if 'Volume = offset * 255' in l) + """
            writeSettings();readSettings();
            CHECK(gs.SoundVolume==offset*17 && gs.MusicVolume==offset*17);
        }
    }
    using D=AndroidDeathScreen;
    Player[0].Flags=PF_DEAD;
    numplayers=2;CHECK(!SW_DeathInput());
    numplayers=1;CommEnabled=1;CHECK(!SW_DeathInput());
    CommEnabled=0;DemoPlaying=1;CHECK(!SW_DeathInput());
    DemoPlaying=0;QuickLoadNum=-1;
    CHECK(SW_DeathInput() && androidDeathScreen==D::Prompt);
    key=KEYSC_ESC;CHECK(SW_DeathInput() && androidDeathScreen==D::Camera);
    key=KEYSC_ENTER;CHECK(SW_DeathInput() && androidDeathScreen==D::Prompt);
    key=KEYSC_ENTER;CHECK(SW_DeathInput() && SW_DeathRestartRequested() && !loaded);
    Player[0].Flags=0;CHECK(!SW_DeathInput() && !SW_DeathRestartRequested());
    Player[0].Flags=PF_DEAD;QuickLoadNum=2;valid=1;
    CHECK(SW_DeathInput());key=KEYSC_ENTER;
    CHECK(SW_DeathInput() && loaded==1 && exited==1 && !deathRestart);
    valid=2;CHECK(SW_DeathInput());key=KEYSC_ENTER;
    CHECK(SW_DeathInput() && resumed==1 && deathSlot<0 && !deathRestart);
    key=KEYSC_SPACE;CHECK(SW_DeathInput() && deathRestart && loaded==2);
    return 0;
}
"""
with tempfile.TemporaryDirectory(dir=root/'android/build') as tmp:
    tmp=Path(tmp)
    (tmp/'test.cpp').write_text(src)
    for args in (['clang.exe','--target=x86_64-pc-windows-msvc','-std=c++17','-ffreestanding','-fno-stack-protector',
                  '-I',root/'source/build/include','-c','test.cpp','-o','test.obj'],
                 ['ld.lld.exe','-flavor','link','/dll','/noentry','/nodefaultlib','test.obj','/out:test.dll']):
        result=subprocess.run([llvm/args[0],*args[1:]],cwd=tmp,capture_output=True,text=True)
        if result.returncode:
            raise RuntimeError(str(analyze(result.stderr+result.stdout))[:600])
    lib=ctypes.CDLL(str(tmp/'test.dll'))
    line=lib.test()
    _ctypes.FreeLibrary(lib._handle)
    assert not line,src.splitlines()[line-1]
    print('PASS defaults, zero, repeated volume round trips, slider steps, death camera/restart/load/failure and MP/demo exclusions')
