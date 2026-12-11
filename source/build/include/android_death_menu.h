#pragma once

#include "menus.h"
#include "savegame.h"

static bool AndroidShowDeathPrompt(int playerNum)
{
    static bool offered = false;
    auto const &player = *g_player[playerNum].ps;
    if (!(player.gm & MODE_GAME) || sprite[player.i].extra > 0)
    {
        offered = false;
        return false;
    }

    if ((player.gm & MODE_MENU) && g_currentMenu == MENU_RESETPLAYER)
        offered = true;

    if (offered || player.gm != MODE_GAME || g_netServer || ud.multimode >= 2
        || ud.recstat == 2 || !g_quickload || !g_quickload->isValid())
        return false;

    offered = true;
    Menu_Open(playerNum);
    Menu_Change(MENU_RESETPLAYER);
    return true;
}
