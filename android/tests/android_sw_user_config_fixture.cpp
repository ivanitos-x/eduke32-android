#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

#include "compat.h"
#include "scriplib.h"

#define OSD_Printf printf
#include "source/sw/src/android_user_config.inc"

namespace fs = std::filesystem;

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
    fs::remove(shared);
    fs::create_directory(shared);
    campaign = load(dragon);
    assert(SW_UserConfigPath.empty());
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
    SCRIPT_Free(campaign);
    puts("Shadow Warrior shared audio, video and controls switch, restart, saved options, conflict and reset passed");
}
