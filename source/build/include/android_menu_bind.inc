#ifdef __ANDROID__
#include "android_menu_video_settings.h"

static int32_t newAndroidRenderer;
static char const *MEOSN_ANDROID_RENDERER[] = { AndroidMenuRenderers[0].title, AndroidMenuRenderers[1].title, AndroidMenuRenderers[2].title };
static int32_t MEOSV_ANDROID_RENDERER[] = { AndroidMenuRenderers[0].protocol, AndroidMenuRenderers[1].protocol, AndroidMenuRenderers[2].protocol };
static MenuOptionSet_t MEOS_ANDROID_RENDERER = MAKE_MENUOPTIONSET(MEOSN_ANDROID_RENDERER, MEOSV_ANDROID_RENDERER, 0x2);
static MenuOption_t MEO_ANDROID_RENDERER = MAKE_MENUOPTION(&MF_Redfont, &MEOS_ANDROID_RENDERER, &newAndroidRenderer);
static MenuEntry_t ME_ANDROID_RENDERER =
    MAKE_MENUENTRY("Renderer:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_ANDROID_RENDERER, Option);

static MenuOption_t MEO_ANDROID_Y_SHEAR = MAKE_MENUOPTION(&MF_Redfont, &MEOS_OffOn, &r_yshearing);
static MenuEntry_t ME_ANDROID_Y_SHEAR =
    MAKE_MENUENTRY("Y-Shearing:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_ANDROID_Y_SHEAR, Option);
static int32_t androidFPSCounter;
static MenuOption_t MEO_ANDROID_FPS_COUNTER = MAKE_MENUOPTION(&MF_Redfont, &MEOS_OffOn, &androidFPSCounter);
static MenuEntry_t ME_ANDROID_FPS_COUNTER =
    MAKE_MENUENTRY("FPS Counter:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_ANDROID_FPS_COUNTER, Option);

static char const *MEOSN_ANDROID_TEXTURE_FILTER[AndroidMenuTextureFilterCount];
static MenuEntry_t ME_ANDROID_TEXTURE_FILTER =
    MAKE_MENUENTRY("Textures:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_DISPLAYSETUP_TEXFILTER, Option);

static int32_t androidAnisotropy;
static char const *MEOSN_ANDROID_ANISOTROPY[AndroidMenuAnisotropyCount];
static MenuOptionSet_t MEOS_ANDROID_ANISOTROPY = MAKE_MENUOPTIONSET(MEOSN_ANDROID_ANISOTROPY, nullptr, 0x2);
static MenuOption_t MEO_ANDROID_ANISOTROPY = MAKE_MENUOPTION(&MF_Redfont, &MEOS_ANDROID_ANISOTROPY, &androidAnisotropy);
static MenuEntry_t ME_ANDROID_ANISOTROPY =
    MAKE_MENUENTRY("Anisotropy:", &MF_Redfont, &MEF_BigOptionsRt, &MEO_ANDROID_ANISOTROPY, Option);

static MenuLink_t MEO_ANDROID_POLYMER_SETUP = { MENU_POLYMER, MA_Advance };
static MenuEntry_t ME_ANDROID_POLYMER_SETUP =
    MAKE_MENUENTRY("Polymer Setup", &MF_Redfont, &MEF_BigOptionsRt, &MEO_ANDROID_POLYMER_SETUP, Link);

static int Menu_GetAndroidRenderer()
{
    return bpp <= 8 ? 0 : videoGetRenderMode() == REND_POLYMER ? 3 : 2;
}

static MenuEntry_t *Menu_ResolveAndroidItem(AndroidMenuItem item)
{
    switch (item)
    {
        case AndroidMenuItem::ConfirmYes: case AndroidMenuItem::ConfirmNo: return nullptr; // native Duke confirmation dialog
        case AndroidMenuItem::NewGame: return &ME_MAIN_NEWGAME;
        case AndroidMenuItem::Load: return &ME_MAIN_LOADGAME;
        case AndroidMenuItem::Options: return &ME_MAIN_OPTIONS;
        case AndroidMenuItem::Help: return &ME_MAIN_HELP;
        case AndroidMenuItem::Credits: return &ME_MAIN_CREDITS;
        case AndroidMenuItem::Quit: return &ME_MAIN_QUIT;
        case AndroidMenuItem::NewGameInProgress: return &ME_MAIN_NEWGAME_INGAME;
        case AndroidMenuItem::Save: return &ME_MAIN_SAVEGAME;
        case AndroidMenuItem::EndGame: return &ME_MAIN_QUITTOTITLE;
        case AndroidMenuItem::QuitGame: return &ME_MAIN_QUITGAME;
        case AndroidMenuItem::GameSetup: return &ME_OPTIONS_GAMESETUP;
        case AndroidMenuItem::Display: return &ME_OPTIONS_DISPLAYSETUP;
        case AndroidMenuItem::Sound: return &ME_OPTIONS_SOUNDSETUP;
        case AndroidMenuItem::TouchSetup: return &ME_OPTIONS_TOUCHSETUP_TOP;
        case AndroidMenuItem::ParentalLock: return &ME_ADULTMODE;
        case AndroidMenuItem::AutoAim: return &ME_GAMESETUP_AIM_AUTO;
        case AndroidMenuItem::QuickSwitch: return &ME_GAMESETUP_QUICKSWITCH;
        case AndroidMenuItem::CrouchLock: return &ME_GAMESETUP_CROUCHLOCK;
#if DIAGNOSTICS
        case AndroidMenuItem::Diagnostics: return &ME_ANDROID_DIAG;
#endif
        case AndroidMenuItem::Interactive: return &ME_INTERACTIVE;
        case AndroidMenuItem::ShowUse: return &ME_SHOW_USE;
        case AndroidMenuItem::SaveSetup: return &ME_GAMESETUP_SAVESETUP;
        case AndroidMenuItem::Cheats: return &ME_OPTIONS_CHEATS;
        case AndroidMenuItem::Sensitivity: return &ME_TOUCHSENS;
        case AndroidMenuItem::Buttons: return &ME_TOUCHBUTTONS;
        case AndroidMenuItem::Arrange: return &ME_TOUCHLAYOUT;
        case AndroidMenuItem::RunSensitivity: return &ME_TOUCHSETUP_SENSITIVITY_MOVE;
        case AndroidMenuItem::StrafeSensitivity: return &ME_TOUCHSETUP_SENSITIVITY_STRAFE;
        case AndroidMenuItem::LookSensitivity: return &ME_TOUCHSETUP_SENSITIVITY_LOOK;
        case AndroidMenuItem::TurnSensitivity: return &ME_TOUCHSETUP_SENSITIVITY_TURN;
        case AndroidMenuItem::Spacer: return &ME_Space2_Redfont;
        case AndroidMenuItem::Invert: return &ME_TOUCHSETUP_INVERT;
        case AndroidMenuItem::Renderer: return &ME_ANDROID_RENDERER;
        case AndroidMenuItem::FrameLimit: return &ME_VIDEOSETUP_FRAMELIMIT;
        case AndroidMenuItem::YShearing: return &ME_ANDROID_Y_SHEAR;
        case AndroidMenuItem::FPSCounter: return &ME_ANDROID_FPS_COUNTER;
        case AndroidMenuItem::Apply: return &ME_VIDEOSETUP_APPLY;
        case AndroidMenuItem::TextureFilter: return &ME_ANDROID_TEXTURE_FILTER;
        case AndroidMenuItem::Anisotropy: return &ME_ANDROID_ANISOTROPY;
        case AndroidMenuItem::PolymerSetup: return &ME_ANDROID_POLYMER_SETUP;
    }
    return nullptr;
}

template <int Capacity>
static void Menu_BindAndroidScreen(AndroidMenuScreen screen, MenuMenu_t &menu, MenuEntry_t *(&entries)[Capacity])
{
    int count;
    const auto items = AndroidMenuItems(screen, &count);
    Bassert(count > 0 && count <= Capacity);
    menu.numEntries = (count <= Capacity) ? count : Capacity;
    for (int index = 0; index < menu.numEntries; ++index)
        entries[index] = Menu_ResolveAndroidItem(items[index]);
}

static void Menu_BindAndroidScreens()
{
    androidInteractive = AndroidInteractiveEnabled();
    androidShowUse = AndroidShowUseEnabled();
    AndroidUpdateUseRow();
    androidMP3 = AndroidMusicMp3Enabled();
#if DIAGNOSTICS
    androidDebug = AndroidDiagnosticsEnabled();
#endif
    Menu_BindAndroidScreen(AndroidMenuScreen::Main, M_MAIN, MEL_MAIN);
    Menu_BindAndroidScreen(AndroidMenuScreen::Pause, M_MAIN_INGAME, MEL_MAIN_INGAME);
    Menu_BindAndroidScreen(AndroidMenuScreen::Options, M_OPTIONS, MEL_OPTIONS);
    Menu_BindAndroidScreen(AndroidMenuScreen::GameSetup, M_GAMESETUP, MEL_GAMESETUP);
    Menu_BindAndroidScreen(AndroidMenuScreen::TouchSetup, M_TOUCHSETUP, MEL_TOUCHSETUP);
    Menu_BindAndroidScreen(AndroidMenuScreen::TouchSensitivity, M_TOUCHSENS, MEL_TOUCHSENS);
    Menu_BindAndroidScreen(AndroidMenuScreen::Video, M_VIDEOSETUP, MEL_VIDEOSETUP);
    ME_VIDEOSETUP_APPLY.name = "Apply Renderer";
    for (int i = 0; i < AndroidMenuTextureFilterCount; ++i)
        MEOSN_ANDROID_TEXTURE_FILTER[i] = AndroidMenuTextureFilterName(i);
    for (int i = 0; i < AndroidMenuAnisotropyCount; ++i)
        MEOSN_ANDROID_ANISOTROPY[i] = AndroidMenuAnisotropyName(i);

    auto &textureOptions = *MEO_DISPLAYSETUP_TEXFILTER.options;
    textureOptions.optionNames = MEOSN_ANDROID_TEXTURE_FILTER;
    textureOptions.optionValues = nullptr;
    textureOptions.numOptions = AndroidMenuTextureFilterCount;
}

void AndroidProcessVideoChange()
{
    int const mode = AndroidMenuTakeRenderer();
    if (mode >= 0)
    {
        bool allowed = !nogl;
#ifdef GAMEFLAG_NOCLASSIC
        if (mode == 0 && (g_gameType & GAMEFLAG_NOCLASSIC))
            allowed = false;
#endif
#ifdef GAMEFLAG_NOPOLYMER
        if (mode == 3 && (g_gameType & GAMEFLAG_NOPOLYMER))
            allowed = false;
#endif
        int const renderer = mode == 0 ? REND_CLASSIC : mode == 3 ? REND_POLYMER : REND_POLYMOST;
        if (allowed && videoSetAndroidRenderer(renderer))
        {
            ud.setup.bpp = bpp;
            onvideomodechange(bpp > 8);
            G_UpdateScreenArea();
            CONFIG_WriteSetup(0);
            AndroidMenuReportRenderer(mode == 2 && bpp == 16 ? 1 : mode);
        }
        else
        {
            newAndroidRenderer = Menu_GetAndroidRenderer();
            AndroidMenuReportRenderer(-1);
        }
    }
}

static void Menu_UpdateAndroidVideoSetup()
{
    AndroidProcessVideoChange();
    MenuEntry_DisableOnCondition(&ME_VIDEOSETUP_APPLY, newAndroidRenderer == Menu_GetAndroidRenderer());
    int const renderer = videoGetRenderMode();
    int const anisotropyCount = AndroidVideoAnisotropyOptions();
    MEOS_ANDROID_ANISOTROPY.numOptions = anisotropyCount;
    androidAnisotropy = AndroidVideoAnisotropyIndex(anisotropyCount);
    MenuEntry_DisableOnCondition(&ME_ANDROID_TEXTURE_FILTER, renderer == REND_CLASSIC);
    MenuEntry_DisableOnCondition(&ME_ANDROID_ANISOTROPY, renderer == REND_CLASSIC || anisotropyCount <= 1);
    MenuEntry_HideOnCondition(&ME_ANDROID_POLYMER_SETUP, renderer != REND_POLYMER);
    MenuEntry_HideOnCondition(&ME_ANDROID_Y_SHEAR, renderer != REND_POLYMOST && renderer != REND_POLYMER);
}

static void Menu_OpenAndroidVideoSetup()
{
    androidFPSCounter = ud.showfps != 0;
    static AndroidMenuFrameLimits limits;
    static char labels[AndroidMenuFrameLimits::MaxRates][16];
    static char const *names[AndroidMenuFrameLimits::MaxRates + 1];
    limits.read();
    auto &rates = limits.values;
    int const rateCount = limits.rateCount;
    for (int i = 0; i < rateCount; ++i)
    {
        Bsnprintf(labels[i], sizeof(labels[i]), "%d fps", rates[i]);
        names[i] = labels[i];
    }
    names[rateCount] = "Unlimited";
    auto &options = *MEO_VIDEOSETUP_FRAMELIMIT.options;
    options.optionNames = names;
    options.optionValues = rates;
    options.numOptions = rateCount + 1;
    options.features = 0x2 | 0x4; // Match Auto aim's cycling and search the unsorted Unlimited entry.

    newAndroidRenderer = Menu_GetAndroidRenderer();
    newmaxfps = r_maxfps;
    if (limits.indexOf(newmaxfps) >= 0)
        return;

    int const actual = AndroidMenuCurrentRefreshRate();
    newmaxfps = rates[limits.nearestIndex(actual)];
}

static void Menu_ApplyAndroidFPSCounter()
{
    ud.showfps = androidFPSCounter;
    CONFIG_WriteSetup(0);
}

static void Menu_ApplyAndroidFrameLimit()
{
    r_maxfps = newmaxfps;
    AndroidVideoApplyFrameLimit();
    CONFIG_WriteSetup(0);
}

static void Menu_ApplyAndroidTextureFilter()
{
    AndroidVideoApplyTextureFilter();
    CONFIG_WriteSetup(0);
}

static void Menu_ApplyAndroidAnisotropy()
{
    glanisotropy = 1 << androidAnisotropy;
    gltexapplyprops();
    CONFIG_WriteSetup(0);
}

static void Menu_ApplyAndroidRenderer()
{
    AndroidMenuSelectRenderer(Menu_GetAndroidRenderer(), newAndroidRenderer);
}
#endif
