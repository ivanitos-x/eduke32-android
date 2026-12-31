#include "android_runtime_options.h"
#include "android_menu_runtime.h"

static int32_t androidInteractive, androidShowUse;
static MenuOption_t MEO_INTERACTIVE = MAKE_MENUOPTION(&MF_Redfont, &MEOS_OffOn, &androidInteractive);
static MenuOption_t MEO_SHOW_USE = MAKE_MENUOPTION(&MF_Redfont, &MEOS_OffOn, &androidShowUse);
static MenuEntry_t ME_INTERACTIVE = MAKE_MENUENTRY(AndroidGameSetupRuntimeGet(AndroidMenuItem::Interactive)->title, &MF_Redfont, &MEF_BigOptionsRt, &MEO_INTERACTIVE, Option);
static MenuEntry_t ME_SHOW_USE = MAKE_MENUENTRY(AndroidGameSetupRuntimeGet(AndroidMenuItem::ShowUse)->title, &MF_Redfont, &MEF_BigOptionsRt, &MEO_SHOW_USE, Option);

static void AndroidUpdateUseRow()
{
    if (AndroidGameSetupRuntimeVisible(AndroidMenuItem::ShowUse,androidInteractive!=0)) ME_SHOW_USE.flags &= ~MEF_Hidden;
    else ME_SHOW_USE.flags |= MEF_Hidden;
}

static int32_t androidMP3;
static MenuOption_t MEO_ANDROID_MP3 = MAKE_MENUOPTION(&MF_Redfont, &MEOS_OffOn, &androidMP3);
static MenuEntry_t ME_ANDROID_MP3 = MAKE_MENUENTRY("Enable MP3:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_ANDROID_MP3, Option);
#if DIAGNOSTICS
static int32_t androidDebug;
static MenuOption_t MEO_ANDROID_DIAG = MAKE_MENUOPTION(&MF_Redfont, &MEOS_OffOn, &androidDebug);
static MenuEntry_t ME_ANDROID_DIAG = MAKE_MENUENTRY(AndroidGameSetupRuntimeGet(AndroidMenuItem::Diagnostics)->title, &MF_Redfont, &MEF_BigOptionsRt, &MEO_ANDROID_DIAG, Option);
#endif

static void Menu_ApplyRuntimeOption(MenuEntry_t *entry)
{
    if (entry == &ME_INTERACTIVE)
    {
        AndroidSetInteractive(androidInteractive != 0);
        AndroidUpdateUseRow();
    }
    if (entry == &ME_SHOW_USE) AndroidSetShowUse(androidShowUse != 0);
    if (entry == &ME_ANDROID_MP3)
        AndroidApplyMusicMp3(androidMP3 != 0);
#if DIAGNOSTICS
    if (entry == &ME_ANDROID_DIAG)
        AndroidSetDiagnostics(androidDebug != 0);
#endif
}
