// Characterize the actual Duke/RR native menu adapter without launching a game.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "android_cheats.h"
enum { Option, Link };
struct MenuOption_t { int *font,*options,*data; int current; };
struct MenuEntry_t { const char *name; int *font,*format; void *entry; int type,flags,ytop,ybottom; };
struct MenuMenu_t { int numEntries; };
#define MAKE_MENUOPTION(...) { __VA_ARGS__, -1 }
#define MAKE_MENUENTRY(...) { __VA_ARGS__, 0, 0, 0 }
static int MF_Redfont,MEOS_NoYes,MEF_BigOptionsRt,MEO_NULL;
static struct { int god,noclip,showallmap,recstat,player_skill; } ud{};
static struct Player { int gm,nocheat; } player{1,0};
static struct { Player *ps; } g_player[1]={{&player}};
static int myconnectindex=0,numplayers=1,g_netServer=0,FURY=0,NAM_WW2GI=0;
static int DEER=0,RRRA=0,g_freezeEnemyAI=0,g_unlimitedAmmo=0;
static constexpr int MODE_GAME=1;
static constexpr int CHEAT_CORNHOLIO=0,CHEAT_CLIP=20,CHEAT_SHOWMAP=17,CHEAT_WEAPONS=21,
                     CHEAT_KEYS=23,CHEAT_INVENTORY=22,CHEAT_STUFF=1;
static constexpr int NUMCHEATFUNCS=21,CHEATFUNC_GOD=1,CHEATFUNC_CLIP=11,CHEATFUNC_GIVEWEAPONS=3,
                     CHEATFUNC_GIVEKEYS=6,CHEATFUNC_GIVEINVENTORY=5,CHEATFUNC_GIVEEVERYTHING=2,CHEATFUNC_SHOWMAP=9;
static MenuEntry_t ME_ENTERCHEAT{}, ME_CheatCodes[NUMCHEATFUNCS]{};
static uint32_t cl_cheatmask;
static char CheatStrings[40][4]{};
static int pending=-1, calls=0, fillCalls=0;
static void Menu_DoCheat(int code) { pending=code; ++calls; }
static void G_FillCheatAmmo(bool all) { assert(all); ++fillCalls; }
static void MenuEntry_DisableOnCondition(MenuEntry_t *entry,int32_t enabled) {
    entry->flags = enabled ? entry->flags|1 : entry->flags&~1;
}
static void MenuEntry_HideOnCondition(MenuEntry_t *entry,int32_t hidden) {
    entry->flags = hidden ? entry->flags|2 : entry->flags&~2;
}
#include "android_cheats_build_menu.inc"
static void pendingCheck(AndroidCheat id,int value,int native) {
    pending=-1;int before=calls;
    assert(AndroidBuildCheatActivate(id,value));
    assert(pending==native && calls==before+(native!=-1));
}
int main(){
    MenuMenu_t menu{};AndroidBuildCheatBind(menu);AndroidBuildCheatRefresh();
    auto mask=AndroidBuildCheatMask();
    const AndroidCheatDescriptor *rows[AndroidCheatCount];
    int n=AndroidCheatRows(mask,rows,AndroidCheatCount);
#if defined(ANDROID_CHEATS_RR)
    assert(menu.numEntries==1+n+NUMCHEATFUNCS-7 && MEL_CHEATS[0]==&ME_ENTERCHEAT);
    int offset=1;
#else
    assert(menu.numEntries==n && n==9);
    int offset=0;
#endif
    for(int i=0;i<n;++i) {
        auto *entry=MEL_CHEATS[offset+i];
        auto id=AndroidBuildCheatId(entry);
        assert(id==rows[i]->id && entry->name==rows[i]->label);
        assert(entry->type==(rows[i]->toggle?Option:Link));
    }
    pendingCheck(AndroidCheat::GodMode,1,CHEAT_CORNHOLIO);
    pendingCheck(AndroidCheat::GodMode,0,-1);
    ud.god=1;AndroidBuildCheatRefresh();
    assert(androidBuildCheatValues[int(AndroidCheat::GodMode)]==1);
    pendingCheck(AndroidCheat::GodMode,0,CHEAT_CORNHOLIO);
    pendingCheck(AndroidCheat::NoClip,1,CHEAT_CLIP);
    pendingCheck(AndroidCheat::AllWeapons,1,CHEAT_WEAPONS);
    pendingCheck(AndroidCheat::AllKeys,1,CHEAT_KEYS);
    pendingCheck(AndroidCheat::Inventory,1,CHEAT_INVENTORY);
    pendingCheck(AndroidCheat::ItemsWeaponsKeys,1,CHEAT_STUFF);
    assert(!AndroidBuildCheatActivate(AndroidCheat::Everything,1));
    assert(!AndroidBuildCheatActivate(AndroidCheat::FullHealth,1));
#if defined(ANDROID_CHEATS_RR)
    assert(!AndroidBuildCheatActivate(AndroidCheat::FreezeAI,1) && !AndroidBuildCheatActivate(AndroidCheat::UnlimitedAmmo,1));
    assert(!AndroidBuildCheatActivate(AndroidCheat::FullMap,1));
    assert(androidBuildCheatEntries[int(AndroidCheat::FullMap)].flags&2);
    cl_cheatmask=1u<<CHEATFUNC_SHOWMAP;CheatStrings[CHEAT_SHOWMAP][0]='x';AndroidBuildCheatRefresh();
    assert(!(androidBuildCheatEntries[int(AndroidCheat::FullMap)].flags&2));
    pendingCheck(AndroidCheat::FullMap,1,CHEAT_SHOWMAP);
    RRRA=1;player.nocheat=1;assert(!AndroidBuildCheatActivate(AndroidCheat::GodMode,1));
    player.nocheat=0;RRRA=0;
#else
    pendingCheck(AndroidCheat::FullMap,1,CHEAT_SHOWMAP);
    assert(AndroidBuildCheatActivate(AndroidCheat::FreezeAI,1)&&g_freezeEnemyAI);
    assert(AndroidBuildCheatActivate(AndroidCheat::UnlimitedAmmo,1)&&g_unlimitedAmmo&&fillCalls==1);
    assert(AndroidBuildCheatActivate(AndroidCheat::UnlimitedAmmo,1)&&fillCalls==1);
    assert(AndroidBuildCheatActivate(AndroidCheat::UnlimitedAmmo,0)&&!g_unlimitedAmmo);
    NAM_WW2GI=1;assert(!AndroidBuildCheatActivate(AndroidCheat::AllKeys,1));NAM_WW2GI=0;
#endif
    ud.player_skill=4;assert(!AndroidBuildCheatActivate(AndroidCheat::NoClip,1));ud.player_skill=0;
    // The native queue decides whether recorded demos execute cheats. Do not
    // suppress an existing menu action while recording; RR only hid playback.
    ud.recstat=1;pendingCheck(AndroidCheat::AllWeapons,1,CHEAT_WEAPONS);
#if defined(ANDROID_CHEATS_RR)
    ud.recstat=2;assert(!AndroidBuildCheatActivate(AndroidCheat::GodMode,1));
#else
    ud.recstat=2;assert(AndroidBuildCheatActivate(AndroidCheat::FreezeAI,0));
#endif
    ud.recstat=0;
    for(int reason=0;reason<4;++reason){
        numplayers=reason==0?2:1;g_netServer=reason==1;ud.recstat=0;
        player.gm=reason==2?0:MODE_GAME;g_player[0].ps=reason==3?nullptr:&player;
        int before=calls;
        for(int i=0;i<AndroidCheatCount;++i)
            assert(!AndroidBuildCheatActivate(static_cast<AndroidCheat>(i),1));
        assert(calls==before);
    }
    std::printf("PASS Build cheat adapter rows=%d native calls=%d\n",n,calls);
}
