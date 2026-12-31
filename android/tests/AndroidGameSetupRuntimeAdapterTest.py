"""Actual generated NB and Exhumed Game Setup runtime tail, both build modes."""
from pathlib import Path
import os,sys,subprocess,tempfile
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'android'));from legacy_menu_source import legacy_menu_source
assert len(sys.argv)==2,'pinned Rednukem reference source directory required'
ex=legacy_menu_source(Path(sys.argv[1]),'exhumed').decode()
a=ex.index('''                bool const active = AndroidInteractiveEnabled();
                char const *rows[5]''');b=ex.index('''                break;
            }
            case AndroidMenuItem::Display:''',a)
block=ex[a:b]
cm=(root/'android/app/jni/nblood.cmake').read_text();a=cm.index('#if DIAGNOSTICS\n    static CGameMenuItemZBool debugRow(AndroidGameSetupRuntimeGet');b=cm.index('    menuOptionsGame.Add(&itemBloodQAV, false);]=]',a);nb=cm[a:b]
prefix=r'''
#include "android_menu_runtime.h"
#include <vector>
#include <cassert>
#include <cstring>
#include <cstdio>
#define ARRAY_SIZE(x) (int(sizeof(x)/sizeof((x)[0])))
#define ARRAY_SSIZE(x) ARRAY_SIZE(x)
bool interactive=false,show=false,diag=false,gShowCrosshair=false;
int writes=0,selected=-1;
std::vector<const char *> presented;
bool AndroidInteractiveEnabled(){return interactive;}bool AndroidShowUseEnabled(){return show;}bool AndroidDiagnosticsEnabled(){return diag;}
void AndroidSetInteractive(bool x){interactive=x;++writes;}void AndroidSetShowUse(bool x){show=x;++writes;}void AndroidSetDiagnostics(bool x){diag=x;++writes;}
int ChoosePage(char const* title,char const**rows,int count){assert(!std::strcmp(title,"GAME SETUP"));presented.assign(rows,rows+count);return selected;}
struct CGameMenuItem{int m_nY=0;};
struct CGameMenuItemZBool:CGameMenuItem{
    const char *title;bool at20=false,bNoDraw=false,bCanSelect=true,bEnable=true;
    void(*callback)(CGameMenuItemZBool*);void(*pPreDrawCallback)(CGameMenuItem*)=nullptr;
    CGameMenuItemZBool(const char*t,int,int,int y,int,bool value,void(*cb)(CGameMenuItemZBool*),const char*,const char*):title(t),at20(value),callback(cb){m_nY=y;}
};
struct {std::vector<CGameMenuItemZBool*>rows;void Add(CGameMenuItemZBool*x,bool){rows.push_back(x);}}menuOptionsGame;
void exPage(){
'''
fixture=r'''
}
void nbSetup(){menuOptionsGame.rows.clear();
'''+nb+r'''
}
int main(){
    nbSetup();auto const &rows=menuOptionsGame.rows;assert(rows.size()==2+DIAGNOSTICS);
    assert(!std::strcmp(rows[0]->title,"INTERACTIVE OBJECTS:")&&!std::strcmp(rows[1]->title,"  SHOW USE BUTTON:"));
    assert(rows[0]->m_nY==170-10*DIAGNOSTICS&&rows[1]->m_nY==180-10*DIAGNOSTICS);
#if DIAGNOSTICS
    assert(!std::strcmp(rows[2]->title,"DIAGNOSTICS:")&&rows[2]->m_nY==180);
#endif
    for(bool active:{false,true})for(bool shown:{false,true}){interactive=active;show=shown;rows[0]->pPreDrawCallback(rows[0]);
        assert(rows[0]->at20==active&&rows[1]->at20==shown);
        assert(rows[1]->bNoDraw==!active&&rows[1]->bCanSelect==active&&rows[1]->bEnable==active);
        int n=writes;rows[0]->at20=!active;rows[0]->callback(rows[0]);assert(writes==n+1&&interactive==!active&&show==shown);
        n=writes;rows[1]->at20=!shown;rows[1]->callback(rows[1]);assert(writes==n+1&&show==!shown);
    }
    for(bool active:{false,true})for(bool shown:{false,true})for(bool debug:{false,true})for(bool cross:{false,true})for(int choice=-1;choice<6;++choice){
        interactive=active;show=shown;diag=debug;gShowCrosshair=cross;writes=0;selected=choice;exPage();
        int n=2+int(active)+DIAGNOSTICS+1;assert(int(presented.size())==n);
        assert(!std::strcmp(presented[0],cross?"CROSSHAIR  ON":"CROSSHAIR  OFF"));
        assert(!std::strcmp(presented[1],active?"INTERACTIVE OBJECTS  ON":"INTERACTIVE OBJECTS  OFF"));
        if(active)assert(!std::strcmp(presented[2],shown?"  SHOW USE BUTTON  ON":"  SHOW USE BUTTON  OFF"));
#if DIAGNOSTICS
        assert(!std::strcmp(presented[n-2],debug?"DIAGNOSTICS  ON":"DIAGNOSTICS  OFF"));
#endif
        assert(!std::strcmp(presented[n-1],"BACK"));
        assert(gShowCrosshair==(choice==0?!cross:cross));assert(interactive==(choice==1?!active:active));
        assert(show==(active&&choice==2?!shown:shown));
        bool const debugToggle=DIAGNOSTICS&&choice==2+int(active);assert(diag==(debugToggle?!debug:debug));
        assert(writes==int(choice==1||(active&&choice==2)||debugToggle));
    }
    std::printf("PASS actual NB canonical row layout/state and 112 Ex label/semantic choices DIAGNOSTICS=%d\n",DIAGNOSTICS);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp);cpp=d/'proof.cpp';cpp.write_text(prefix+block+fixture)
    inc=root/'source/build/include';runtime=root/'android/app/jni/menu_runtime.cpp'
    for debug in (0,1):
        if os.name=='nt':cmd=['cl','/nologo','/EHsc','/std:c++17','/O2',f'/DDIAGNOSTICS={debug}','/I'+str(inc),str(runtime),str(cpp),'/Fe:proof.exe'];exe=d/'proof.exe'
        else:cmd=['c++','-std=c++17','-O2','-pthread',f'-DDIAGNOSTICS={debug}','-I'+str(inc),str(runtime),str(cpp),'-o','proof'];exe=d/'proof'
        subprocess.run(cmd,cwd=d,check=True);subprocess.run([str(exe)],cwd=d,check=True)
