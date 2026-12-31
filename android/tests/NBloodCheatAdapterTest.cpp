#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "android_menu_runtime.h"
#include "android_cheats.h"
using std::max;
using std::clamp;
#define Bsnprintf std::snprintf
static void require(bool ok){if(!ok)std::abort();}

// Minimal native menu ABI fixture. Exercise the real adapter and common catalog;
// native game effects are deliberately represented by the recorded enum.
struct CGameMenu;
struct CGameMenuItem {
    CGameMenu *pMenu{};
    const char *m_pzText{};
    int m_nFont{},m_nX{},m_nY{},m_nWidth{};
    void (*pPreDrawCallback)(CGameMenuItem*){};
    bool bCanSelect=true,bEnable=true,bNoDraw=false;
};
struct CGameMenu {
    int m_nItems=0, m_nFocus=-1;
    CGameMenuItem *pItemList[128]{};
    void Add(CGameMenuItem *p,bool active){require(m_nItems<128);pItemList[m_nItems]=p;p->pMenu=this;if(active)m_nFocus=m_nItems;m_nItems++;}
};
struct CGameMenuItemTitle:CGameMenuItem {
    CGameMenuItemTitle(const char *s,int f,int x,int y,int){m_pzText=s;m_nFont=f;m_nX=x;m_nY=y;}
};
struct CGameMenuItemChain:CGameMenuItem {
    CGameMenu *at24{};
    void (*at2c)(CGameMenuItemChain*){};
    int at30{};
    CGameMenuItemChain()=default;
    CGameMenuItemChain(const char*s,int f,int x,int y,int w,int,CGameMenu*p,int,void(*cb)(CGameMenuItemChain*),int id){
        m_pzText=s;m_nFont=f;m_nX=x;m_nY=y;m_nWidth=w;at24=p;at2c=cb;at30=id;
    }
};
static CGameMenu menuOptions;
struct MenuFont {
    int large=15,small=9;
    void GetFontInfo(int font,const char*,int*,int *h){*h=font==1?large:small;}
} gMenuTextMgr;
static constexpr int kGameTypeSinglePlayer=0;
static bool gGameStarted=true,gNoClip=false,gFullMap=false;
struct Player{bool godMode=false;} player;
static Player *gMe=&player;
struct{int nGameType=kGameTypeSinglePlayer;}gGameOptions;
struct{bool at0=false,at1=false;}gDemo;
struct CCheatMgr{
    enum CHEATCODE { kCheat1=1,kCheatGriswold=2,kCheatSatchel=3,kCheatEvaGalli=4,kCheatMpkfa=5,
        kCheatIdaho=8,kCheatSpork=15,kCheatGoonies=16,kCheatKeyMaster=22 };
    int calls=0,last=-1;
    void Process(CHEATCODE code,char *arg){require(!arg);calls++;last=code;
        if(code==kCheatMpkfa)gMe->godMode=!gMe->godMode;
        if(code==kCheatEvaGalli)gNoClip=!gNoClip;
        if(code==kCheatGoonies)gFullMap=!gFullMap;
    }
}gCheatMgr;
struct{int calls=0;void Deactivate(){calls++;}}gGameMenuMgr;
#include "../app/jni/nblood_cheats.inc"

int main()
{
    addBloodCheats();
    require(menuOptions.m_nItems==1);
    auto *entry=static_cast<CGameMenuItemChain*>(menuOptions.pItemList[0]);
    auto *menu=entry->at24;
    require(menu->m_nItems==10&&menu->m_nFocus==1);
    auto *title=menu->pItemList[0];
    require(!strcmp(title->m_pzText,"CHEATS"));
    AndroidCheat ids[]={AndroidCheat::GodMode,AndroidCheat::NoClip,AndroidCheat::AllWeapons,AndroidCheat::FullAmmo,
        AndroidCheat::FullHealth,AndroidCheat::FullArmor,AndroidCheat::AllKeys,AndroidCheat::Inventory,AndroidCheat::FullMap};
    int expected[]={5,4,8,1,15,2,22,3,16};
    title->pPreDrawCallback(title);
    for(int j=0;j<9;j++){
        auto *row=static_cast<CGameMenuItemChain*>(menu->pItemList[j+1]);
        require(row->at30==int(ids[j])&&row->m_nFont==1&&row->m_nY==40+17*j&&!row->bNoDraw);
        require(row->m_nY+16<=194);
        require(!strcmp(row->m_pzText,AndroidCheatGet(ids[j])->label));
    }
    for(int mask=0;mask<32;mask++){
        gMe=(mask&1)?&player:nullptr;gGameStarted=bool(mask&2);gGameOptions.nGameType=(mask&4)?0:1;
        gDemo.at0=bool(mask&8);gDemo.at1=bool(mask&16);
        bool allowed=mask==7;
        entry->pPreDrawCallback(entry);
        require(entry->bEnable==allowed&&entry->bCanSelect==allowed);
        for(int j=0;j<9;j++){
            auto *row=static_cast<CGameMenuItemChain*>(menu->pItemList[j+1]);
            row->pPreDrawCallback(row);
            require(row->bEnable==allowed&&row->bCanSelect==allowed);
            int before=gCheatMgr.calls,close=gGameMenuMgr.calls;
            row->at2c(row);
            require(gCheatMgr.calls==before+allowed&&gGameMenuMgr.calls==close+allowed);
            if(allowed)require(gCheatMgr.last==expected[j]);
        }
    }
    gMe=&player;gGameStarted=true;gGameOptions.nGameType=0;gDemo.at0=gDemo.at1=false;
    for(int j=0;j<9;j++){
        auto *row=static_cast<CGameMenuItemChain*>(menu->pItemList[j+1]);
        row->pPreDrawCallback(row);
        require(strncmp(row->m_pzText,AndroidCheatGet(ids[j])->label,strlen(AndroidCheatGet(ids[j])->label))==0);
        if(j==0||j==1||j==8){
            require(strstr(row->m_pzText,"ON")!=nullptr);
            row->at2c(row);row->pPreDrawCallback(row);require(strstr(row->m_pzText,"OFF")!=nullptr);
        }
    }
    CGameMenuItemChain invalid;
    for(int id: {-1,256,int(AndroidCheat::Count),int(AndroidCheat::UnlimitedAmmo),int(AndroidCheat::FreezeAI),
        int(AndroidCheat::Everything),int(AndroidCheat::ItemsWeaponsKeys)}){
        invalid.at30=id;int before=gCheatMgr.calls;bloodCheat(&invalid);require(gCheatMgr.calls==before);
    }
    // A mod's larger font cannot overlap; the title lays out native focus rows.
    gMenuTextMgr.large=30;gMenuTextMgr.small=24;
    for(int focus=1;focus<=9;focus++){
        menu->m_nFocus=focus;title->pPreDrawCallback(title);
        require(!menu->pItemList[focus]->bNoDraw);
        int prior=-100;
        for(int j=1;j<=9;j++){
            auto *row=menu->pItemList[j];
            if(row->bNoDraw){require(row->m_nY==-200);continue;}
            require(row->m_nFont==3&&row->m_nY>=40&&row->m_nY+25<=194&&row->m_nY-prior>=26);
            prior=row->m_nY;
        }
    }
    std::puts("PASS NB native 9 shared rows, 288 gate/action cases, live toggles, invalid/unsupported ids and oversized-font scrolling");
}
