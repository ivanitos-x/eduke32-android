// Resolve the common Cheats row through Blood's own handler.
static bool bloodCanCheat()
{
    return gMe && gGameStarted && gGameOptions.nGameType == kGameTypeSinglePlayer && !gDemo.at0 && !gDemo.at1;
}

static void bloodCheat(CGameMenuItemChain *item)
{
    if (!bloodCanCheat()) return;
    gCheatMgr.Process(static_cast<CCheatMgr::CHEATCODE>(item->at30), nullptr);
    gGameMenuMgr.Deactivate();
}

static void addBloodCheats()
{
    int count;
    auto items = AndroidMenuItems(AndroidMenuScreen::Options, &count);
    for (int i = 0; i < count; ++i)
    {
        if (items[i] != AndroidMenuItem::Cheats) continue;
        static CGameMenu cheats;
        static CGameMenuItemTitle title("CHEATS", 1, 160, 20, 2038);
        static CGameMenuItemChain entry("CHEATS", 1, 0, 170, 320, 1, &cheats, -1, nullptr, 0);
        entry.pPreDrawCallback = [](CGameMenuItem *it) {
            it->bEnable = it->bCanSelect = bloodCanCheat();
            it->m_pzText = it->bEnable ? "CHEATS" : "CHEATS (IN GAME)";
        };
        static CGameMenuItemChain rows[] = {
            {"GOD MODE", 1, 0, 55, 320, 1, nullptr, -1, bloodCheat, CCheatMgr::kCheatMpkfa},
            {"NO CLIP", 1, 0, 75, 320, 1, nullptr, -1, bloodCheat, CCheatMgr::kCheatEvaGalli},
            {"FULL HEALTH", 1, 0, 95, 320, 1, nullptr, -1, bloodCheat, CCheatMgr::kCheatSpork},
            {"FULL ARMOR", 1, 0, 115, 320, 1, nullptr, -1, bloodCheat, CCheatMgr::kCheatGriswold},
            {"ALL KEYS", 1, 0, 135, 320, 1, nullptr, -1, bloodCheat, CCheatMgr::kCheatKeyMaster},
            {"INVENTORY", 1, 0, 155, 320, 1, nullptr, -1, bloodCheat, CCheatMgr::kCheatSatchel},
        };
        cheats.Add(&title, false);
        // Read the player and collision flags again after loading or changing maps.
        for (auto &row : rows)
        {
            row.pPreDrawCallback = [](CGameMenuItem *it) {
                auto *chain = static_cast<CGameMenuItemChain *>(it);
                it->bEnable = it->bCanSelect = bloodCanCheat();
                if (chain->at30 == CCheatMgr::kCheatMpkfa)
                    it->m_pzText = gMe && gMe->godMode ? "GOD MODE   ON" : "GOD MODE   OFF";
                else if (chain->at30 == CCheatMgr::kCheatEvaGalli)
                    it->m_pzText = gNoClip ? "NO CLIP   ON" : "NO CLIP   OFF";
            };
            cheats.Add(&row, &row == rows);
        }
        menuOptions.Add(&entry, false);
        break;
    }
}
