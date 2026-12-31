// Android name ownership only: no save path, format or slot mutations.
static CGameMenuItemZEditBitmap *nbSaveNameRow;
static int nbSaveNameRequest;
static char nbSaveNameBackup[256];

static void NBloodFinishSaveName(bool accepted, const char *name)
{
    auto *row = nbSaveNameRow;
    if (!row) return;
    nbSaveNameRow = nullptr;
    nbSaveNameRequest = 0;
    if (accepted)
        Bstrncpyz(row->at20, name, row->at24);
    else
        memcpy(row->at20, nbSaveNameBackup, row->at24);
    row->bScan = 0;
    gGameMenuMgr.m_bScanning = false;
    gSaveGameActive = false;
    keyFlushScans();
    keyFlushChars();
    KB_ClearKeyDown(sc_Enter);
    KB_ClearKeyDown(sc_kpad_Enter);
    if (accepted && row->at30)
    {
        CGameMenuEvent event = { kMenuEventEnter, 0 };
        row->at30(row, &event); // Callback may deactivate and clear the menu.
    }
}

static void NBloodCancelSaveName()
{
    if (!nbSaveNameRow) return;
    AndroidMenuCancelSaveName(nbSaveNameRequest);
    NBloodFinishSaveName(false, nullptr);
}

static bool NBloodPollSaveName()
{
    if (!nbSaveNameRow) return false;
    auto result = AndroidMenuPollSaveName(nbSaveNameRequest);
    if (result.status)
        NBloodFinishSaveName(result.status == 1, result.name);
    else
        Bstrncpyz(nbSaveNameRow->at20, result.name, nbSaveNameRow->at24);
    return true;
}

static void NBloodBeginSaveName(CGameMenuItemZEditBitmap *row)
{
    if (nbSaveNameRow || !row || !row->at35 || !row->at30 || !row->at20 ||
        row->at24 < 2 || unsigned(row->at24) > sizeof(nbSaveNameBackup)) return;
    memcpy(nbSaveNameBackup, row->at20, row->at24);
    if (row->at37) row->at20[0] = 0;
    row->bScan = 1;
    gGameMenuMgr.m_bScanning = true;
    keyFlushScans();
    keyFlushChars();
    nbSaveNameRow = row;
    // Blood stores the level filename separately and draws it for blank names.
    nbSaveNameRequest = AndroidMenuRequestSaveName(row->at20, !row->at37, row->at24 - 1, true);
    if (!nbSaveNameRequest) NBloodFinishSaveName(false, nullptr);
}
