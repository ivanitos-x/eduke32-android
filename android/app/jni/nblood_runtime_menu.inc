#include "android_runtime_options.h"
#include "polymer.h"
#include "android_polymer_menu_resolution.h"

extern void CONFIG_WriteSettings(void);
extern void G_RefreshLights(void);
static CGameMenu androidPolymerPage;
static CGameMenuItemChain androidPolymerLink("POLYMER SETUP", 3, 66, 90, 180, 0, &androidPolymerPage, -1, NULL, 0);

static void BloodPolymerChange(int *setting, int value)
{
    if (setting)
    {
        if (*setting == value) return;
        polymer_applyMenuSettings(setting == &pr_lighting ? value : pr_lighting,
            setting == &r_pr_maxlightpasses ? value : r_pr_maxlightpasses,
            setting == &pr_shadows ? value : pr_shadows,
            setting == &pr_shadowcount ? value : pr_shadowcount,
            setting == &pr_shadowdetail ? value : pr_shadowdetail);
    }
    else polymer_resetMenuDefaults();
    G_RefreshLights();
    CONFIG_WriteSettings();
}

static void BloodPolymerSetup()
{
    static char const *modes[] = { "OFF", "FULL", "MAP ONLY" };
    static char const *sizes[] = { "128PX", "256PX", "512PX" };
    static_assert(ARRAY_SIZE(sizes)==AndroidPolymerShadowResolutionCount);
    static CGameMenuItemTitle title("POLYMER SETUP", 1, 160, 20, 2038);
    static CGameMenuItemZCycle lights("DYNAMIC LIGHTS:", 3, 66, 42, 180, 0,
        [](CGameMenuItemZCycle *it) { BloodPolymerChange(&pr_lighting, it->m_nFocus); }, modes, ARRAY_SIZE(modes), 0);
    static CGameMenuItemSlider passes("LIGHT CNT:", 3, 66, 59, 180, 1, 1, PR_MAXPLANELIGHTS, 1,
        [](CGameMenuItemSlider *it) { BloodPolymerChange(&r_pr_maxlightpasses, it->nValue); }, -1, -1, kMenuSliderValue);
    static CGameMenuItemZBool shadows("DYNAMIC SHADOWS:", 3, 66, 76, 180, false,
        [](CGameMenuItemZBool *it) { BloodPolymerChange(&pr_shadows, it->at20); }, "ON", "OFF");
    static CGameMenuItemSlider count("SHADOW CNT:", 3, 66, 93, 180, 1, 1, 64, 1,
        [](CGameMenuItemSlider *it) { BloodPolymerChange(&pr_shadowcount, it->nValue); }, -1, -1, kMenuSliderValue);
    static CGameMenuItemZCycle detail("SHADOW RES:", 3, 66, 110, 180, 0,
        [](CGameMenuItemZCycle *it) {
            if (AndroidPolymerShadowResolutionChange(pr_shadowdetail,glinfo.maxTextureSize,it->m_nFocus))
                BloodPolymerChange(&pr_shadowdetail, it->m_nFocus);
        }, sizes, ARRAY_SIZE(sizes), 0);
    static CGameMenuItemZBool playerShadow("PLAYER SHADOW:", 3, 66, 144, 180, false,
        [](CGameMenuItemZBool *it) { pr_playerShadow = it->at20; CONFIG_WriteSettings(); }, "ON", "OFF");
    playerShadow.pPreDrawCallback = [](CGameMenuItem *) { playerShadow.at20 = pr_playerShadow; };
    static CGameMenuItemZBool blood("BLOODCM LIGHTS:", 3, 66, 127, 180, false,
        [](CGameMenuItemZBool *it) { AndroidSetBloodLights(it->at20); G_RefreshLights(); }, "ON", "OFF");
    blood.pPreDrawCallback = [](CGameMenuItem *) { blood.at20 = AndroidBloodLightsEnabled(); };
    static CGameMenuItemChain reset("RESET TO DEFAULTS", 3, 66, 168, 180, 0, NULL, -1,
        [](CGameMenuItemChain *) { BloodPolymerChange(nullptr, 0); }, 0);
    lights.pPreDrawCallback = [](CGameMenuItem *) {
        lights.m_nFocus = clamp(pr_lighting, 0, 2);
        passes.nValue = r_pr_maxlightpasses;
        shadows.at20 = pr_shadows;
        count.nValue = pr_shadowcount;
        detail.m_nItems = AndroidPolymerShadowResolutionOptions(glinfo.maxTextureSize);
        detail.m_nFocus = AndroidPolymerShadowResolutionIndex(pr_shadowdetail,glinfo.maxTextureSize);
        passes.bEnable = passes.bCanSelect = pr_lighting != 0;
        detail.bEnable = detail.bCanSelect = count.bEnable = count.bCanSelect = pr_shadows != 0;
        passes.bNoDraw = !passes.bEnable;
        count.bNoDraw = detail.bNoDraw = !count.bEnable;
    };
    androidPolymerPage.Add(&title, false);
    androidPolymerPage.Add(&lights, true);
    androidPolymerPage.Add(&passes, false);
    androidPolymerPage.Add(&shadows, false);
    androidPolymerPage.Add(&count, false);
    androidPolymerPage.Add(&detail, false);
    androidPolymerPage.Add(&blood, false);
    androidPolymerPage.Add(&playerShadow, false);
    androidPolymerPage.Add(&reset, false);
    androidPolymerPage.Add(&itemBloodQAV, false);
}
