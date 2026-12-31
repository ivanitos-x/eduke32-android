// Build-style native save-name adapter. The broker owns only modal text;
// the engine retains slot selection, overwrite confirmation, save hashes and file format.
#include "android_menu_runtime.h"

enum class AndroidBuildSavePhase : uint8_t { Idle, Confirm, Confirmed, Requested };
static AndroidBuildSavePhase androidBuildSavePhase=AndroidBuildSavePhase::Idle;
static int androidBuildSaveRequest=0, androidBuildSaveSlot=-1;
static bool androidBuildSaveOverwrite=false;
static char androidBuildSavePath[BMAX_PATH], androidBuildSaveInitial[MAXSAVEGAMENAME+1];

static void AndroidBuildSaveReset(bool cancel)
{
    int const request=androidBuildSaveRequest;
    androidBuildSavePhase=AndroidBuildSavePhase::Idle;
    androidBuildSaveRequest=0;
    androidBuildSaveSlot=-1;
    if (cancel)
    {
        if (request>0) AndroidMenuCancelSaveName(request);
        save_xxh=0;
        ME_SAVE_NEW.name=s_NewSaveGame;
    }
}

static bool AndroidBuildSaveOwner()
{
    if (androidBuildSaveSlot < 0 || androidBuildSaveSlot != M_SAVE.currentEntry ||
        unsigned(androidBuildSaveSlot) > unsigned(g_nummenusaves))
        return false;
    if (!androidBuildSaveSlot) return true;
    auto const &sv=g_menusaves[androidBuildSaveSlot-1].brief;
    return sv.isValid()==androidBuildSaveOverwrite && !strcmp(sv.path,androidBuildSavePath);
}

static void AndroidBuildSaveStart()
{
    if (g_currentMenu!=MENU_SAVE || !AndroidBuildSaveOwner())
    {
        AndroidBuildSaveReset(true);
        return;
    }
    androidBuildSaveRequest=AndroidMenuRequestSaveName(androidBuildSaveInitial,androidBuildSaveOverwrite,
                                                      MAXSAVEGAMENAME,true);
    if (androidBuildSaveRequest <= 0)
        AndroidBuildSaveReset(true);
    else
        androidBuildSavePhase=AndroidBuildSavePhase::Requested;
}

static void AndroidBuildSaveActivate()
{
    if (androidBuildSavePhase != AndroidBuildSavePhase::Idle) return;
    int const slot=M_SAVE.currentEntry;
    if (slot<0 || unsigned(slot)>unsigned(g_nummenusaves)) return;
    androidBuildSaveSlot=slot;
    androidBuildSaveOverwrite=false;
    androidBuildSavePath[0]=androidBuildSaveInitial[0]=0;
    if (slot)
    {
        auto const &sv=g_menusaves[slot-1].brief;
        androidBuildSaveOverwrite=sv.isValid();
        strncpy(androidBuildSavePath,sv.path,sizeof(androidBuildSavePath)-1);
        androidBuildSavePath[sizeof(androidBuildSavePath)-1]=0;
        strncpy(androidBuildSaveInitial,sv.name,MAXSAVEGAMENAME);
        androidBuildSaveInitial[MAXSAVEGAMENAME]=0;
    }
    // Run the original native activation, including the overwrite question.
    Menu_EntryStringActivate();
    if (androidBuildSaveOverwrite)
    {
        if (g_currentMenu==MENU_SAVEVERIFY)
            androidBuildSavePhase=AndroidBuildSavePhase::Confirm;
        else
            AndroidBuildSaveReset(true);
    }
    else
        AndroidBuildSaveStart();
}

static void AndroidBuildSaveConfirm(bool accepted)
{
    if (androidBuildSavePhase != AndroidBuildSavePhase::Confirm) return;
    if (!accepted || !AndroidBuildSaveOwner())
        AndroidBuildSaveReset(true);
    else
        androidBuildSavePhase=AndroidBuildSavePhase::Confirmed;
}

// Return true only when modal save-name input consumed this frame. The
// native overwrite confirmation must continue to receive its normal input.
static bool AndroidBuildSavePoll()
{
    if (androidBuildSavePhase==AndroidBuildSavePhase::Idle) return false;
    if (androidBuildSavePhase==AndroidBuildSavePhase::Confirm)
    {
        if (g_currentMenu!=MENU_SAVEVERIFY || !AndroidBuildSaveOwner())
            AndroidBuildSaveReset(true);
        return false;
    }
    if (g_currentMenu!=MENU_SAVE || !AndroidBuildSaveOwner())
    {
        AndroidBuildSaveReset(true);
        return false;
    }
    if (androidBuildSavePhase==AndroidBuildSavePhase::Confirmed)
    {
        AndroidBuildSaveStart();
        return true;
    }
    auto result=AndroidMenuPollSaveName(androidBuildSaveRequest);
    if (result.status==0) return true;
    if (result.status!=1)
    {
        // Poll already consumed this terminal broker result.
        androidBuildSaveRequest=0;
        AndroidBuildSaveReset(true);
        return true;
    }
    // Retire ownership before the native submit closes or changes menus.
    char input[MAXSAVEGAMENAME+1];
    strncpy(input,result.name,MAXSAVEGAMENAME);
    input[MAXSAVEGAMENAME]=0;
    AndroidBuildSaveReset(false);
    Menu_EntryStringSubmit(input);
    return true;
}
