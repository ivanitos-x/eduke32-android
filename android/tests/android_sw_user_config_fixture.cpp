#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

#include "compat.h"
#include "scriplib.h"

#define OSD_Printf printf
#include "source/sw/src/android_user_config.inc"

namespace fs = std::filesystem;

// Source-extracted startup route and actual restoration wrapper. The
// generated cvar and explicit autoexec stand in for existing local files.
static int32_t r_maxfps, generatedRate, explicitRate;
static uint64_t g_frameDelay;
static bool explicitAutoexec;
static int calls;
static uint64_t calcFrameDelay(int fps)
{
    return fps == -2 ? 0 : fps == -1 ? 60 : fps == 0 ? 1000 : static_cast<uint64_t>(fps);
}
static void OSD_Exec(char const *name)
{
    if (calls++ == 0)
    {
        assert(std::strcmp(name, "voidsw_cvars.cfg") == 0);
        r_maxfps = generatedRate;
        g_frameDelay = calcFrameDelay(r_maxfps);
    }
    else
    {
        assert(calls == 2 && std::strcmp(name, "voidsw_autoexec.cfg") == 0);
        assert(g_frameDelay == calcFrameDelay(r_maxfps));
        if (explicitAutoexec)
        {
            r_maxfps = explicitRate;
            g_frameDelay = calcFrameDelay(r_maxfps);
        }
    }
}
#include "sw_frame_restore.inc"
static int StartupRate(int stale, bool override = false, int chosen = 0)
{
    generatedRate = stale;
    explicitAutoexec = override;
    explicitRate = chosen;
    calls = 0;
#define APPBASENAME "voidsw"
#define EDUKE_ANDROID_VOIDSW 1
#include "sw_frame_startup.inc"
#undef EDUKE_ANDROID_VOIDSW
#undef APPBASENAME
    assert(calls == 2 && g_frameDelay == calcFrameDelay(r_maxfps));
    return r_maxfps;
}

static std::string scopedPath(fs::path const &path)
{
    return "/" + fs::absolute(path).relative_path().generic_string();
}

static void writeFixture(std::string const &profile, int volume, int fov, int voxels, int polymer, int netlevel, const char *group)
{
    std::ofstream config(profile + "/voidsw.cfg");
    config << "[Sound Setup]\nFXVolume=" << volume << "\nMusicVolume=" << volume
           << "\n[Screen Setup]\nPolymer=" << polymer << "\nMaxFPS=120"
           << "\n[Options]\nFOV=" << fov << "\nVoxels=" << voxels << "\nNetLevel=" << netlevel
           << "\n[Controls]\nUseMouse=1\n[KeyDefinitions]\nJump=\"Space\" \"\""
           << "\n[Setup]\nSelectedGRP=\"" << group << "\"\n";
}

static int number(int handle, const char *section, const char *key)
{
    int value = -999;
    assert(SCRIPT_GetNumber(handle, section, key, &value) == 0);
    return value;
}

int main()
{
    fs::create_directories("settings-home/.config/eduke32");
    fs::create_directories("settings-root/addons/wanton");
    fs::create_directories("settings-root/addons/dragon");
    auto const home = scopedPath("settings-home");
    auto const original = scopedPath("settings-root");
    auto const wanton = original + "/addons/wanton";
    auto const dragon = original + "/addons/dragon";
    writeFixture(original, 192, 100, 1, 0, 1, "SW.GRP");
    writeFixture(wanton, 240, 110, 0, 1, 4, "WT.GRP");
    writeFixture(dragon, 0, 120, 0, 1, 8, "TD.GRP");

    auto load = [&](std::string const &profile) {
        int handle = SCRIPT_Load((profile + "/voidsw.cfg").c_str());
        assert(handle >= 0);
        return SW_ApplyUserConfig(handle, profile.c_str(), home.c_str());
    };
    int campaign = load(wanton);
    // Existing migration from Original already supplies MaxFPS=120.
    int runtimeRate = 60;
    assert(SW_ApplySharedFrameLimit(runtimeRate) && runtimeRate == 120);
    assert(StartupRate(60) == 120 && StartupRate(60, true, 77) == 77);
    assert(number(campaign, "Sound Setup", "FXVolume") == 192);
    assert(number(campaign, "Options", "FOV") == 100);
    assert(number(campaign, "Options", "Voxels") == 1);
    assert(number(campaign, "Options", "NetLevel") == 4);
    assert(number(campaign, "Screen Setup", "Polymer") == 1);
    SCRIPT_PutNumber(campaign, "Sound Setup", "FXVolume", 0, 0, 0);
    SCRIPT_PutNumber(campaign, "Screen Setup", "MaxFPS", 90, 0, 0);
    SCRIPT_PutNumber(campaign, "Controls", "UseMouse", 0, 0, 0);
    assert(SW_SaveUserConfig(campaign, (wanton + "/voidsw.cfg").c_str()));
    SCRIPT_Free(campaign);

    campaign = SCRIPT_Load((wanton + "/voidsw.cfg").c_str());
    assert(number(campaign, "Sound Setup", "FXVolume") == 240);
    assert(number(campaign, "Options", "FOV") == 110);
    assert(number(campaign, "Controls", "UseMouse") == 1);
    assert(strcmp(SCRIPT_GetRaw(campaign, "Setup", "SelectedGRP"), "\"WT.GRP\"") == 0);
    SCRIPT_Free(campaign);
    for (auto const &profile : {dragon, original, wanton})
    {
        campaign = load(profile);
        assert(number(campaign, "Sound Setup", "FXVolume") == 0);
        assert(number(campaign, "Screen Setup", "MaxFPS") == 90);
        // The old generated local cvar may immediately reintroduce a stale
        // value. The startup hook restores the current shared preference.
        runtimeRate = profile == original ? 60 : profile == wanton ? -2 : 120;
        assert(SW_ApplySharedFrameLimit(runtimeRate) && runtimeRate == 90);
        assert(StartupRate(60) == 90 && StartupRate(60, true, 0) == 0);
        assert(number(campaign, "Controls", "UseMouse") == 0);
        assert(number(campaign, "Screen Setup", "Polymer") == (profile == original ? 0 : 1));
        assert(number(campaign, "Options", "NetLevel") == (profile == original ? 1 : profile == wanton ? 4 : 8));
        SCRIPT_Free(campaign);
    }

    struct Settings {
#define FIELD(name) int name = 0;
        SW_SHARED_USER_OPTIONS(FIELD)
#undef FIELD
        int MouseAimingType = 0, MouseSpeed = 0, FlipStereo = 0, NetLevel = 0;
    } loaded, current;
    loaded.FOV = 130;
    loaded.NetLevel = 7;
    current.FOV = 100;
    current.NetLevel = 3;
    SW_KeepUserOptions(loaded, current);
    assert(loaded.FOV == 100 && loaded.NetLevel == 7);

    auto const shared = home + "/.config/eduke32/voidsw-user.cfg";
    // Exercise A->B->A with exact native values, including uncapped modes
    // and positive custom values which are not display-menu choices.
    for (int choice : {-2, -1, 0, 30, 137, 1000})
    {
        campaign = load(wanton);
        SCRIPT_PutNumber(campaign, "Screen Setup", "MaxFPS", choice, 0, 0);
        assert(SW_SaveUserConfig(campaign, (wanton + "/voidsw.cfg").c_str()));
        SCRIPT_Free(campaign);
        for (auto const &profile : {wanton, dragon, wanton})
        {
            campaign = load(profile);
            runtimeRate = profile == dragon ? 60 : 90;
            assert(SW_ApplySharedFrameLimit(runtimeRate) && runtimeRate == choice);
            assert(StartupRate(60) == choice && StartupRate(60, true, -2) == -2);
            assert(number(campaign, "Options", "NetLevel") == (profile == dragon ? 8 : 4));
            SCRIPT_Free(campaign);
        }
    }
    for (auto const *raw : {"", "broken", "90garbage", "90 garbage", "2147483648",
                            "99999999999999999999999999", "0x", "0x 5A", "0x-2", "0x+5A", "0x0x5A", "-3", "29", "1001"})
    {
        std::ofstream(shared) << "[Screen Setup]\nMaxFPS=" << raw << "\nYShearing=1\n";
        campaign = load(original);
        runtimeRate = 77;
        assert(!SW_ApplySharedFrameLimit(runtimeRate) && runtimeRate == 77);
        assert(StartupRate(77) == 77 && StartupRate(77, true, 0) == 0);
        SCRIPT_Free(campaign);
    }
    for (auto const *raw : {"0x5A", " 90 ", "+90"})
    {
        int parsed = -999;
        assert(SW_ParseSharedFrameLimit(raw, parsed) && parsed == 90);
    }
    std::ofstream(shared) << "[Screen Setup]\nYShearing=1\n";
    campaign = load(original);
    runtimeRate = -2;
    assert(!SW_ApplySharedFrameLimit(runtimeRate) && runtimeRate == -2);
    SCRIPT_Free(campaign);
    fs::remove(shared);
    // Missing shared file on the original campaign retains the local cvar.
    campaign = load(original);
    runtimeRate = 0;
    assert(!SW_ApplySharedFrameLimit(runtimeRate) && runtimeRate == 0);
    SCRIPT_Free(campaign);
    fs::create_directory(shared);
    campaign = load(dragon);
    assert(SW_UserConfigPath.empty());
    runtimeRate = -1;
    assert(!SW_ApplySharedFrameLimit(runtimeRate) && runtimeRate == -1);
    assert(number(campaign, "Sound Setup", "FXVolume") == 0);
    assert(number(campaign, "Options", "FOV") == 120);
    SCRIPT_Free(campaign);
    fs::remove(shared);
    std::ofstream(shared) << "[Android]\nResetUserPreferences = 1\n";
    campaign = load(wanton);
    int volume = -1;
    assert(SCRIPT_GetNumber(campaign, "Sound Setup", "FXVolume", &volume) != 0);
    assert(number(campaign, "Options", "NetLevel") == 4);
    assert(number(campaign, "Screen Setup", "Polymer") == 1);
    runtimeRate = 144;
    assert(!SW_ApplySharedFrameLimit(runtimeRate) && runtimeRate == 144);
    SCRIPT_Free(campaign);
    puts("Shadow Warrior shared audio, video and controls switch, restart, saved options, conflict and reset passed");
}
