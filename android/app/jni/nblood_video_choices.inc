// The actual NBlood renderer supports the common six GL filter modes in the same order.
#include "../../../source/build/include/android_menu_video_settings.h"
#include "../../../source/build/include/android_nblood_video_choices.h"

static_assert(TEXFILTER_OFF==0 && TEXFILTER_ON==5 && NUMGLFILTERMODES==AndroidMenuTextureFilterCount,
    "Verify Blood native filter mode mapping before exposing the common menu");
static NBloodAnisotropyChoices bloodAnisoChoices;
static const char *bloodFilterNames[AndroidMenuTextureFilterCount] = {"Nearest"};
static const char *bloodAnisoNames[] = {"Off"};
static bool BloodIsGLVideo()
{
    int const mode=videoGetRenderMode();
    return mode==REND_POLYMOST || mode==REND_POLYMER;
}
static void BloodApplyMenuFilter(CGameMenuItemZCycle *it)
{
    int const filter=it->m_nFocus;
    if (!BloodIsGLVideo() || unsigned(filter)>=AndroidMenuTextureFilterCount || filter==gltexfiltermode) return;
    int const originalAniso=glanisotropy;
    gltexfiltermode=filter;
    AndroidVideoApplyTextureFilter();
    // Native sampler reset clamps both globals; don't persist an unrelated edit.
    glanisotropy=originalAniso;
    CONFIG_WriteSettings();
}
static void BloodApplyMenuAniso(CGameMenuItemZCycle *it)
{
    if (!BloodIsGLVideo() || unsigned(it->m_nFocus)>=unsigned(bloodAnisoChoices.count)) return;
    int const value=bloodAnisoChoices.values[it->m_nFocus];
    int const limit=NBloodAnisotropyChoices::hardwareLimit(glinfo.maxanisotropy);
    if (limit<=1 || value<1 || value>limit || value==glanisotropy) return;
    int const originalFilter=gltexfiltermode;
    glanisotropy=value;
    gltexapplyprops();
    gltexfiltermode=originalFilter;
    CONFIG_WriteSettings();
}
static CGameMenuItemZCycle bloodFilterRow("TEXTURES:",3,66,0,180,0,BloodApplyMenuFilter,bloodFilterNames,1,0);
static CGameMenuItemZCycle bloodAnisoRow("ANISOTROPY:",3,66,0,180,0,BloodApplyMenuAniso,bloodAnisoNames,1,0);
static void BloodRefreshVideoChoices()
{
    bool const enabled=BloodIsGLVideo();
    for (int i=0;i<AndroidMenuTextureFilterCount;++i) bloodFilterNames[i]=AndroidMenuTextureFilterName(i);
    bloodFilterRow.SetTextArray(bloodFilterNames,AndroidMenuTextureFilterCount,clamp(gltexfiltermode,0,AndroidMenuTextureFilterCount-1));
    bloodFilterRow.bEnable=bloodFilterRow.bCanSelect=enabled;
    bloodAnisoChoices.read(glanisotropy,glinfo.maxanisotropy);
    bloodAnisoRow.SetTextArray(bloodAnisoChoices.names,bloodAnisoChoices.count,bloodAnisoChoices.selected);
    bloodAnisoRow.bEnable=bloodAnisoRow.bCanSelect=enabled && bloodAnisoChoices.limit>1;
}
