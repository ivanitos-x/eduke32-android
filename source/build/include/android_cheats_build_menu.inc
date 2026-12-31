// Android Build-style cheat menu. Layout/dispatch is shared; the game's
// native stores, player/edition guards, and queued cheat handlers stay local.
#include "android_cheats.h"

static void Menu_DoCheat(int32_t cheatID);
static void MenuEntry_DisableOnCondition(MenuEntry_t *entry, int32_t condition);
static void MenuEntry_HideOnCondition(MenuEntry_t *entry, int32_t condition);
static int32_t androidBuildCheatValues[AndroidCheatCount];
static MenuOption_t androidBuildCheatOptions[AndroidCheatCount];
static MenuEntry_t androidBuildCheatEntries[AndroidCheatCount];
#if defined(ANDROID_CHEATS_RR)
static MenuEntry_t *MEL_CHEATS[AndroidCheatCount + NUMCHEATFUNCS + 1];
#else
static MenuEntry_t *MEL_CHEATS[AndroidCheatCount];
#endif

static AndroidCheatMask AndroidBuildCheatMask()
{
    auto mask = AndroidCheatBit(AndroidCheat::GodMode) | AndroidCheatBit(AndroidCheat::NoClip) |
                AndroidCheatBit(AndroidCheat::AllWeapons) | AndroidCheatBit(AndroidCheat::Inventory) |
                AndroidCheatBit(AndroidCheat::FullMap) | AndroidCheatBit(AndroidCheat::ItemsWeaponsKeys);
#if defined(ANDROID_CHEATS_RR)
    if (DEER) return 0;
    mask |= AndroidCheatBit(AndroidCheat::AllKeys);
#else
    if (!NAM_WW2GI) mask |= AndroidCheatBit(AndroidCheat::AllKeys);
    mask |= AndroidCheatBit(AndroidCheat::UnlimitedAmmo) | AndroidCheatBit(AndroidCheat::FreezeAI);
#endif
    return mask;
}

static AndroidCheat AndroidBuildCheatId(MenuEntry_t const *entry)
{
    for (int i=0;i<AndroidCheatCount;++i)
        if (entry == &androidBuildCheatEntries[i])
            return static_cast<AndroidCheat>(i);
    return AndroidCheat::Count;
}

static bool AndroidBuildCheatState(AndroidCheat id)
{
    switch(id)
    {
        case AndroidCheat::GodMode: return ud.god != 0;
        case AndroidCheat::NoClip: return ud.noclip != 0;
        case AndroidCheat::FullMap: return ud.showallmap != 0;
#if !defined(ANDROID_CHEATS_RR)
        case AndroidCheat::FreezeAI: return g_freezeEnemyAI != 0;
        case AndroidCheat::UnlimitedAmmo: return g_unlimitedAmmo != 0;
#endif
        default: return false;
    }
}

#if defined(ANDROID_CHEATS_RR)
// The native code-entry flow unlocks full map and other advanced cheats.
static bool AndroidBuildCheatVisible(AndroidCheat id)
{
    return id != AndroidCheat::FullMap ||
           ((cl_cheatmask & (1u << CHEATFUNC_SHOWMAP)) && CheatStrings[CHEAT_SHOWMAP][0]);
}
#endif

static bool AndroidBuildCheatAllowed(void *, AndroidCheat id)
{
    auto const player = g_player[myconnectindex].ps;
    if (numplayers != 1 || g_netServer || !player || !(player->gm & MODE_GAME))
        return false;
#if defined(ANDROID_CHEATS_RR)
    if (DEER || ud.recstat == 2 || ud.player_skill >= 4 || (RRRA && player->nocheat) || !AndroidBuildCheatVisible(id))
        return false;
#else
    // Preserve the existing Android-only local toggles, and all restrictions
    // of Duke's queued native cheats (including CON-controlled variants).
    if (!FURY && ud.player_skill == 4 && id != AndroidCheat::FreezeAI && id != AndroidCheat::UnlimitedAmmo)
        return false;
#endif
    return true;
}

struct AndroidBuildCheatRequest { int value; };
static bool AndroidBuildCheatExecute(void *context, AndroidCheat id)
{
    int const value = static_cast<AndroidBuildCheatRequest *>(context)->value;
    switch(id)
    {
        case AndroidCheat::GodMode:
            if (value != AndroidBuildCheatState(id)) Menu_DoCheat(CHEAT_CORNHOLIO);
            return true;
        case AndroidCheat::NoClip:
            if (value != AndroidBuildCheatState(id)) Menu_DoCheat(CHEAT_CLIP);
            return true;
        case AndroidCheat::FullMap:
            if (value != AndroidBuildCheatState(id)) Menu_DoCheat(CHEAT_SHOWMAP);
            return true;
        case AndroidCheat::AllWeapons: Menu_DoCheat(CHEAT_WEAPONS); return true;
        case AndroidCheat::AllKeys: Menu_DoCheat(CHEAT_KEYS); return true;
        case AndroidCheat::Inventory: Menu_DoCheat(CHEAT_INVENTORY); return true;
        case AndroidCheat::ItemsWeaponsKeys: Menu_DoCheat(CHEAT_STUFF); return true;
#if !defined(ANDROID_CHEATS_RR)
        case AndroidCheat::FreezeAI:
            g_freezeEnemyAI=value;
            return true;
        case AndroidCheat::UnlimitedAmmo:
            if (value && !g_unlimitedAmmo) G_FillCheatAmmo(true);
            g_unlimitedAmmo=value;
            return true;
#endif
        default: return false;
    }
}

static bool AndroidBuildCheatActivate(AndroidCheat id, int value)
{
    AndroidBuildCheatRequest request{value};
    return AndroidCheatInvoke(AndroidBuildCheatMask(), id, &request,
                              AndroidBuildCheatAllowed, AndroidBuildCheatExecute);
}

#if defined(ANDROID_CHEATS_RR)
static bool AndroidBuildCheatNativeAlias(int i)
{
    return i==CHEATFUNC_GOD || i==CHEATFUNC_CLIP || i==CHEATFUNC_GIVEWEAPONS ||
           i==CHEATFUNC_GIVEKEYS || i==CHEATFUNC_GIVEINVENTORY ||
           i==CHEATFUNC_GIVEEVERYTHING || i==CHEATFUNC_SHOWMAP;
}
#endif

static void AndroidBuildCheatBind(MenuMenu_t &menu)
{
    AndroidCheatDescriptor const *rows[AndroidCheatCount];
    int count=AndroidCheatRows(AndroidBuildCheatMask(), rows, AndroidCheatCount);
    int out=0;
#if defined(ANDROID_CHEATS_RR)
    MEL_CHEATS[out++]=&ME_ENTERCHEAT;
#endif
    for(int row=0;row<count;++row)
    {
        auto const &descriptor=*rows[row];
        int i=static_cast<int>(descriptor.id);
        if (descriptor.toggle)
        {
            androidBuildCheatOptions[i]=MAKE_MENUOPTION(&MF_Redfont, &MEOS_NoYes, &androidBuildCheatValues[i]);
            androidBuildCheatEntries[i]=MAKE_MENUENTRY(descriptor.label, &MF_Redfont, &MEF_BigOptionsRt,
                                                       &androidBuildCheatOptions[i], Option);
        }
        else
            androidBuildCheatEntries[i]=MAKE_MENUENTRY(descriptor.label, &MF_Redfont, &MEF_BigOptionsRt, &MEO_NULL, Link);
        MEL_CHEATS[out++]=&androidBuildCheatEntries[i];
    }
#if defined(ANDROID_CHEATS_RR)
    // Preserve every non-aliased native code, warp/skill and original unlock mask.
    for(int i=0;i<NUMCHEATFUNCS;++i)
        if (!AndroidBuildCheatNativeAlias(i))
            MEL_CHEATS[out++]=&ME_CheatCodes[i];
#endif
    menu.numEntries=out;
}

static void AndroidBuildCheatRefresh()
{
    auto const mask=AndroidBuildCheatMask();
    for(int i=0;i<AndroidCheatCount;++i)
    {
        auto id=static_cast<AndroidCheat>(i);
        if (!(mask & AndroidCheatBit(id))) continue;
        auto *entry=&androidBuildCheatEntries[i];
        androidBuildCheatValues[i]=AndroidBuildCheatState(id);
#if defined(ANDROID_CHEATS_RR)
        MenuEntry_HideOnCondition(entry,!AndroidBuildCheatVisible(id));
#endif
        MenuEntry_DisableOnCondition(entry,!AndroidBuildCheatAllowed(nullptr,id));
    }
}
