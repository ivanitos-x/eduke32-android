#include "android_menu_runtime.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdlib>

// Exercise the actual Android actor hook without loading retail data or GL.
enum { kStatProjectile, kStatFlare, kStatThing, kStatExplosion, kStatItem,
       kMissileFlareRegular, kMissileFlareAlt, kThingArmedProxBomb,
       kThingArmedRemoteBomb, PR_LIGHT_PRIO_LOW_GAME };
struct Sprite { int statnum, type; };
struct Light { void *lightptr; int lightcount; } gPolymerLight[1];
int gFrameClock, sintable[2048], rangeSeen, colorSeen;
int klabs(int n) { return std::abs(n); }
void G_AddGameLight(int, int i, int z, int radius, int rgb, int)
{
    assert(i == 0 && z == 128);
    rangeSeen = radius;
    colorSeen = rgb;
    gPolymerLight[i].lightptr = &gPolymerLight[i];
}
void DeleteLight(int i) { gPolymerLight[i].lightptr = nullptr; }
void evaluate(Sprite sprite)
{
    Sprite *pSprite = &sprite;
    int nSprite = 0;
#include "../app/jni/nblood_lights.inc"
}

struct Player { bool godMode; } player, *gMe = &player;
bool gGameStarted = true, gNoClip;
struct { int nGameType; } gGameOptions;
constexpr int kGameTypeSinglePlayer = 0;
struct { bool at0, at1; } gDemo;
struct CCheatMgr
{
    enum CHEATCODE { kCheatMpkfa, kCheatEvaGalli, kCheatSpork, kCheatGriswold, kCheatKeyMaster, kCheatSatchel };
    void Process(CHEATCODE code, void *) {
        if (code == kCheatMpkfa) player.godMode = !player.godMode;
        if (code == kCheatEvaGalli) gNoClip = !gNoClip;
    }
} gCheatMgr;
struct { void Deactivate() {} } gGameMenuMgr;
struct CGameMenuItem {
    bool bEnable, bCanSelect;
    const char *m_pzText;
    void (*pPreDrawCallback)(CGameMenuItem *) = nullptr;
};
struct CGameMenu {
    CGameMenuItem *items[8] = {};
    int count = 0;
    void Add(CGameMenuItem *item, bool) { items[count++] = item; }
} menuOptions;
struct CGameMenuItemTitle : CGameMenuItem {
    CGameMenuItemTitle(const char *,int,int,int,int) {}
};
struct CGameMenuItemChain : CGameMenuItem {
    CGameMenu *menu;
    int at30;
    CGameMenuItemChain(const char *name,int,int,int,int,int,CGameMenu *m,int,
                       void (*)(CGameMenuItemChain *),int code) : menu(m), at30(code) { m_pzText = name; }
};
#include "../app/jni/nblood_cheats.inc"

int main()
{
    AndroidSetFpsLayout(.5f, .5f, 1.f);
    auto pos = AndroidGetFpsPosition(2408,1080);
    assert(pos.x == 267 && pos.y == 100 && pos.zoom == 65536);
    AndroidSetFpsLayout(1.f,0.f,1.5f);
    pos = AndroidGetFpsPosition(1920,1080);
    assert(pos.x == 396 && pos.y == 12 && pos.zoom == 98304);
    AndroidSetFpsLayout(-1.f,0.f,1.f);
    assert(AndroidGetFpsPosition(1920,1080).x == pos.x);
    addBloodCheats();
    auto menu = static_cast<CGameMenuItemChain *>(menuOptions.items[0])->menu;
    assert(menu->count == 7);
    for (int i = 1; i <= 6; ++i)
    {
        auto row = static_cast<CGameMenuItemChain *>(menu->items[i]);
        auto before = row->m_pzText;
        row->pPreDrawCallback(row);
        if (i < 3) {
            assert(std::strstr(row->m_pzText, "OFF"));
            bloodCheat(row);
            row->pPreDrawCallback(row);
            assert(std::strstr(row->m_pzText, " ON"));
            player.godMode = gNoClip = false;
            row->pPreDrawCallback(row);
            assert(std::strstr(row->m_pzText, "OFF"));
        } else assert(row->m_pzText == before);
        gDemo.at1 = true;
        row->pPreDrawCallback(row);
        assert(!row->bEnable);
        gDemo.at1 = false;
    }
    evaluate({kStatItem,kMissileFlareRegular});
    evaluate({kStatThing,kThingArmedRemoteBomb});
    assert(!rangeSeen);
    evaluate({kStatProjectile,kMissileFlareAlt});
    assert(rangeSeen == 1024 && colorSeen == 0x143290);
    evaluate({kStatFlare,kMissileFlareRegular});
    assert(gPolymerLight[0].lightcount == 2);
    evaluate({kStatExplosion,0});
    assert(!gPolymerLight[0].lightptr && !gPolymerLight[0].lightcount);
    sintable[512] = 16384;
    gFrameClock = 32;
    evaluate({kStatThing,kThingArmedProxBomb});
    assert(rangeSeen == 1024 && colorSeen == 0x009000);
    gFrameClock = 64;
    evaluate({kStatThing,kThingArmedProxBomb});
    assert(!gPolymerLight[0].lightptr);
}
