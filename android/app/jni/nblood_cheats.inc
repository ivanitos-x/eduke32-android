#include "android_cheats.h"

// The shared rows define the menu vocabulary; NBlood owns the command numbers,
// player flags, native messages and cheated-save bookkeeping.
using BloodCheat = AndroidCheat;
static constexpr AndroidCheatMask bloodCheatMask =
    AndroidCheatBit(BloodCheat::GodMode) | AndroidCheatBit(BloodCheat::NoClip) |
    AndroidCheatBit(BloodCheat::AllWeapons) | AndroidCheatBit(BloodCheat::FullAmmo) |
    AndroidCheatBit(BloodCheat::FullHealth) | AndroidCheatBit(BloodCheat::FullArmor) |
    AndroidCheatBit(BloodCheat::AllKeys) | AndroidCheatBit(BloodCheat::Inventory) |
    AndroidCheatBit(BloodCheat::FullMap);

static bool bloodCanCheat()
{
    return gMe && gGameStarted && gGameOptions.nGameType == kGameTypeSinglePlayer && !gDemo.at0 && !gDemo.at1;
}

static bool bloodCheatAllowed(void *, AndroidCheat)
{
    return bloodCanCheat();
}

static bool bloodCheatExecute(void *, AndroidCheat id)
{
    CCheatMgr::CHEATCODE code;
    switch (id)
    {
        case BloodCheat::GodMode: code = CCheatMgr::kCheatMpkfa; break;
        case BloodCheat::NoClip: code = CCheatMgr::kCheatEvaGalli; break;
        case BloodCheat::AllWeapons: code = CCheatMgr::kCheatIdaho; break;
        case BloodCheat::FullAmmo: code = CCheatMgr::kCheat1; break;
        case BloodCheat::FullHealth: code = CCheatMgr::kCheatSpork; break;
        case BloodCheat::FullArmor: code = CCheatMgr::kCheatGriswold; break;
        case BloodCheat::AllKeys: code = CCheatMgr::kCheatKeyMaster; break;
        case BloodCheat::Inventory: code = CCheatMgr::kCheatSatchel; break;
        case BloodCheat::FullMap: code = CCheatMgr::kCheatGoonies; break;
        default: return false;
    }
    gCheatMgr.Process(code, nullptr);
    gGameMenuMgr.Deactivate();
    return true;
}

static void bloodCheat(CGameMenuItemChain *item)
{
    if (!item || item->at30 < 0 || item->at30 >= AndroidCheatCount) return;
    AndroidCheatInvoke(bloodCheatMask, static_cast<AndroidCheat>(item->at30),
        nullptr, bloodCheatAllowed, bloodCheatExecute);
}

static void bloodCheatPreDraw(CGameMenuItem *it)
{
    auto *chain = static_cast<CGameMenuItemChain *>(it);
    it->bEnable = it->bCanSelect = bloodCanCheat();
    if (chain->at30 < 0 || chain->at30 >= AndroidCheatCount) return;
    auto const id = static_cast<AndroidCheat>(chain->at30);
    auto const *descriptor = AndroidCheatGet(id);
    if (!descriptor) return;
    bool on;
    switch (id)
    {
        case BloodCheat::GodMode: on = gMe && gMe->godMode; break;
        case BloodCheat::NoClip: on = gNoClip; break;
        case BloodCheat::FullMap: on = gFullMap; break;
        default: it->m_pzText = descriptor->label; return;
    }
    // Each native row keeps its own stable label buffer across draws.
    static char labels[AndroidCheatCount][64];
    auto &label = labels[chain->at30];
    Bsnprintf(label, sizeof(label), "%s   %s", descriptor->label, on ? "ON" : "OFF");
    it->m_pzText = label;
}

static void bloodCheatLayout(CGameMenuItem *title)
{
    // Native 320x200 font 1 is 15px high; nine rows fit at 17px pitch.
    // Modified fonts can use a compact native font and a focus-tracked window.
    // Only drawn rows have a mouse hitbox; native keyboard/touch focus still
    // navigates the entire list, bringing an offscreen row into view.
    auto *menu = title->pMenu;
    int const count = menu->m_nItems - 1;
    if (count <= 0) return;
    constexpr int top = 40, bottom = 194;
    int font = 1, height = 0;
    gMenuTextMgr.GetFontInfo(font, nullptr, nullptr, &height);
    if (height > 15)
    {
        int compactHeight = 0;
        gMenuTextMgr.GetFontInfo(3, nullptr, nullptr, &compactHeight);
        if (compactHeight > 0 && compactHeight < height)
        {
            font = 3;
            height = compactHeight;
        }
    }
    int const pitch = max(17, height + 2);
    int const visible = clamp(1 + (bottom - top - height - 1) / pitch, 1, count);
    static int first = 0;
    first = clamp(first, 0, count-visible);
    int const focus = clamp(menu->m_nFocus-1, 0, count-1);
    if (focus < first) first = focus;
    if (focus >= first+visible) first = focus-visible+1;
    for (int i = 0; i < count; ++i)
    {
        auto *row = menu->pItemList[i+1];
        row->m_nFont = font;
        row->bNoDraw = i < first || i >= first+visible;
        row->m_nY = row->bNoDraw ? -200 : top+(i-first)*pitch;
    }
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
        static CGameMenuItemChain rows[AndroidCheatCount];
        const AndroidCheatDescriptor *descriptors[AndroidCheatCount];
        int const rowCount = AndroidCheatRows(bloodCheatMask, descriptors, AndroidCheatCount);
        if (!rowCount) break;
        title.pPreDrawCallback = bloodCheatLayout;
        cheats.Add(&title, false);
        for (int j = 0; j < rowCount; ++j)
        {
            auto &row = rows[j];
            row = CGameMenuItemChain(descriptors[j]->label, 1, 0, 40+j*17, 320, 1,
                nullptr, -1, bloodCheat, static_cast<int>(descriptors[j]->id));
            row.pPreDrawCallback = bloodCheatPreDraw;
            cheats.Add(&row, j == 0);
        }
        menuOptions.Add(&entry, false);
        break;
    }
}
