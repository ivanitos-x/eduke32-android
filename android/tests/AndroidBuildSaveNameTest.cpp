// Native save-slot owner/confirmation fixture; no real save files.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "android_menu_runtime.h"
#define BMAX_PATH 128
#define MAXSAVEGAMENAME 31
constexpr int MENU_SAVE=1,MENU_SAVEVERIFY=2,MENU_CLOSE=3;
static int g_currentMenu=MENU_SAVE,g_nummenusaves=2;
static struct {int currentEntry;} M_SAVE{};
static const char *s_NewSaveGame="NEW SAVE";
static struct {const char *name;} ME_SAVE_NEW{s_NewSaveGame};
struct Brief {
    char name[MAXSAVEGAMENAME+1],path[BMAX_PATH];
    bool isValid()const{return path[0]!=0;}
};
static struct {Brief brief;} g_menusaves[2];
static uint64_t save_xxh=0;
static int nextRequest=1, requests=0,cancellations=0,saves=0,active=0;
static bool overwriteSeen;
static char initialSeen[80],saved[80];
static AndroidMenuSaveNameResult result;
static void Menu_EntryStringActivate() {
    if(M_SAVE.currentEntry>0){
        save_xxh=123;
        if(g_menusaves[M_SAVE.currentEntry-1].brief.isValid())g_currentMenu=MENU_SAVEVERIFY;
    } else {save_xxh=0;ME_SAVE_NEW.name=nullptr;}
}
static int32_t Menu_EntryStringSubmit(char *name) {
    ++saves;std::strcpy(saved,name);g_currentMenu=MENU_CLOSE;return 0;
}
int AndroidMenuRequestSaveName(const char *initial,bool overwrite,int maxLength,bool allowEmpty) {
    assert(maxLength==MAXSAVEGAMENAME&&allowEmpty);
    ++requests;overwriteSeen=overwrite;std::strcpy(initialSeen,initial);
    result={};return active=nextRequest++;
}
void AndroidMenuCancelSaveName(int id){assert(id==active);++cancellations;active=0;}
AndroidMenuSaveNameResult AndroidMenuPollSaveName(int id){
    assert(id==active);
    auto r=result;if(r.status)active=0;return r;
}
#include "android_save_name_build_menu.inc"
static void setup(int slot) {
    g_currentMenu=MENU_SAVE;M_SAVE.currentEntry=slot;
    std::strcpy(g_menusaves[0].brief.name,"EXISTING SAVE");
    std::strcpy(g_menusaves[0].brief.path,"save0");
    std::strcpy(g_menusaves[1].brief.path,"save1");
}
static void accept(const char*name){
    result.status=1;std::strcpy(result.name,name);
    assert(AndroidBuildSavePoll());
    assert(androidBuildSavePhase==AndroidBuildSavePhase::Idle && !active);
}
int main(){
    setup(0);AndroidBuildSaveActivate();assert(requests==1&&!overwriteSeen&&!initialSeen[0]);
    AndroidBuildSaveActivate();assert(requests==1);
    assert(AndroidBuildSavePoll());accept("CUSTOM");assert(saves==1&&!std::strcmp(saved,"CUSTOM"));
    setup(0);AndroidBuildSaveActivate();accept("");assert(saves==2&&!saved[0]);
    setup(1);AndroidBuildSaveActivate();assert(g_currentMenu==MENU_SAVEVERIFY&&requests==2);
    assert(!AndroidBuildSavePoll());AndroidBuildSaveConfirm(false);assert(requests==2&&saves==2);
    setup(1);AndroidBuildSaveActivate();AndroidBuildSaveConfirm(true);
    assert(requests==2);g_currentMenu=MENU_SAVE;assert(AndroidBuildSavePoll());
    assert(requests==3&&overwriteSeen&&!std::strcmp(initialSeen,"EXISTING SAVE"));
    accept("RENAMED");assert(saves==3&&!std::strcmp(saved,"RENAMED"));
    setup(1);AndroidBuildSaveActivate();AndroidBuildSaveConfirm(true);g_currentMenu=MENU_SAVE;
    assert(AndroidBuildSavePoll());M_SAVE.currentEntry=2;assert(!AndroidBuildSavePoll());
    assert(cancellations==1&&saves==3&&!active);
    setup(1);AndroidBuildSaveActivate();AndroidBuildSaveConfirm(true);g_currentMenu=MENU_SAVE;
    assert(AndroidBuildSavePoll());std::strcpy(g_menusaves[0].brief.path,"OTHER");
    assert(!AndroidBuildSavePoll());assert(cancellations==2&&saves==3);
    setup(0);AndroidBuildSaveActivate();result.status=-1;assert(AndroidBuildSavePoll());
    assert(saves==3&&!active&&androidBuildSavePhase==AndroidBuildSavePhase::Idle);
    setup(0);AndroidBuildSaveActivate();g_currentMenu=MENU_CLOSE;assert(!AndroidBuildSavePoll());
    assert(cancellations==3&&saves==3);
    setup(9);AndroidBuildSaveActivate();assert(androidBuildSavePhase==AndroidBuildSavePhase::Idle);
    std::printf("PASS native save owner: requests=%d cancels=%d saves=%d\n",requests,cancellations,saves);
}
