#pragma once

#include "android_death_prompt.h"
#include "fx_man.h"
#include "premap.h"
#include "savegame.h"
#include "vfs.h"

static bool AndroidReadDeathSave(const char *name, savehead_t &header)
{
    auto const file = kopen4loadfrommod(name, 0);
    if (file == buildvfs_kfd_invalid)
        return false;

    int const status = sv_loadheader(file, 0, &header);
    kclose(file);
    if (status < 0 || header.numplayers != ud.multimode || header.userbytever < ud.userbytever
        || header.volnum != ud.volume_number || header.levnum != ud.level_number)
        return false;

    if (!header.boardfn[0])
        return !G_HaveUserMap();

    // User maps share an episode/level slot. Match the actual map path as well.
    char savedMap[sizeof(header.boardfn) + 1];
    Bmemcpy(savedMap, header.boardfn, sizeof(header.boardfn));
    savedMap[sizeof(header.boardfn)] = '\0';
    Bcorrectfilename(savedMap, 0);
    char map[BMAX_PATH];
    Bstrncpyz(map, G_HaveUserMap() ? boardfilename : currentboardfilename, sizeof(map));
    Bcorrectfilename(map, 0);
    return Bstrcasecmp(savedMap, map) == 0;
}

static savebrief_t *AndroidFindDeathSave()
{
    static savebrief_t latest;
    latest.reset();
    savehead_t header {};
    if (g_quickload && g_quickload->isValid() && AndroidReadDeathSave(g_quickload->path, header))
    {
        latest = *g_quickload;
        return &latest;
    }

    struct Bstat latestInfo {};
    auto *const saves = klistpath("/", "*.esv", BUILDVFS_FIND_FILE);
    for (auto *save = saves; save; save = save->next)
    {
        char path[BMAX_PATH];
        struct Bstat info {};
        if (G_ModDirSnprintf(path, sizeof(path), "%s", save->name) || Bstat(path, &info) != 0
            || !S_ISREG(info.st_mode) || (latest.isValid() && info.st_mtime <= latestInfo.st_mtime))
            continue;

        if (!AndroidReadDeathSave(save->name, header))
            continue;

        Bstrncpyz(latest.path, save->name, sizeof(latest.path));
        Bstrncpyz(latest.name, header.savename, sizeof(latest.name));
        latestInfo = info;
    }
    klistfree(saves);
    return latest.isValid() ? &latest : nullptr;
}

static bool AndroidShowDeathPrompt(int playerNum)
{
    auto &player = *g_player[playerNum].ps;
    if (!(player.gm & MODE_GAME) || sprite[player.i].extra > 0 || g_netServer
        || ud.multimode >= 2 || ud.recstat == 2)
    {
        androidDeathScreen = AndroidDeathScreen::Inactive;
        androidDeathSave = nullptr;
        return false;
    }

    if (player.gm & (MODE_MENU | MODE_DEMO | MODE_EOL | MODE_RESTART))
        return false;

    if (androidDeathScreen == AndroidDeathScreen::Inactive)
    {
        androidDeathSave = AndroidFindDeathSave();
        androidDeathScreen = AndroidDeathScreen::Prompt;
    }

    if (KB_KeyPressed(sc_Escape))
    {
        KB_ClearKeyDown(sc_Escape);
        androidDeathScreen = androidDeathScreen == AndroidDeathScreen::Prompt
            ? AndroidDeathScreen::Camera : AndroidDeathScreen::Prompt;
        return true;
    }
    if (!KB_KeyPressed(sc_Return) && !KB_KeyPressed(sc_Space))
        return false;

    KB_ClearKeyDown(sc_Return);
    KB_ClearKeyDown(sc_Space);
    if (androidDeathScreen == AndroidDeathScreen::Camera)
    {
        androidDeathScreen = AndroidDeathScreen::Prompt;
        return true;
    }

    KB_FlushKeyboardQueue();
    KB_ClearKeysDown();
    FX_StopAllSounds();
    if (androidDeathSave)
    {
        if (G_LoadPlayerMaybeMulti(*androidDeathSave) != 0)
            androidDeathSave = nullptr;
        else
        {
            g_freshload = *androidDeathSave;
            g_quickload = &g_freshload;
            androidDeathSave = nullptr;
            androidDeathScreen = AndroidDeathScreen::Inactive;
        }
    }
    else
    {
        androidDeathScreen = AndroidDeathScreen::Inactive;
        ud.m_volume_number = ud.volume_number;
        ud.m_level_number = ud.level_number;
        ud.m_player_skill = ud.player_skill;
        player.gm = MODE_RESTART;
    }
    return true;
}
