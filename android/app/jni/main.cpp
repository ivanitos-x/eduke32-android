#include "android_menu_runtime.h"
#include <cstdlib>
#include <dirent.h>
#include <strings.h>
#include <atomic>
#include <jni.h>
#include "android_performance_hint.h"
#include "android_atomic_file.h"

static std::atomic<float> androidDisplayRefreshRate{0.f};
extern "C" double AndroidGetDisplayRefreshRate(void)
{
    return androidDisplayRefreshRate.load(std::memory_order_relaxed);
}
#include <fstream>
#include <string>
#include <vector>
#include <unistd.h>
#include <sys/stat.h>

#include <SDL.h>
#include <SDL_system.h>

#include "android_host.h"
#ifndef EDUKE_ANDROID_LEGACY_ADAPTER
#include "demo.h"
#include "menus.h"

extern "C" JNIEXPORT jlong JNICALL
Java_com_codex_eduke32_GameActivity_nativeDemoState(JNIEnv *, jclass)
{
    return static_cast<jlong>(Demo_AndroidState());
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeDemoPause(JNIEnv *, jclass, jboolean pause)
{
    Demo_AndroidPause(pause);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeDemoSeek(JNIEnv *, jclass, jint tick)
{
    Demo_AndroidSeek(tick);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeDemoPreview(JNIEnv *, jclass, jint tick)
{
    Demo_AndroidPreview(tick);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeDemoExportAction(JNIEnv *, jclass)
{
    Demo_AndroidExportAction();
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeDemoExportInsets(JNIEnv *, jclass, jint right, jint bottom)
{
    Menu_SetDemoExportInsets(right, bottom);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_codex_eduke32_GameActivity_nativeDemoExportCancelled(JNIEnv *, jclass)
{
    return Demo_AndroidExportCancelled();
}
#endif
#include "compat.h"
#include "in_android.h"
#ifdef POLYMER
extern char nogl;

#endif
extern int32_t g_bloodCMCompat;
extern "C" int eduke32_android_main(int argc, char const *argv[]);
droidsysinfo_t droidinfo = { 48000, 1024, 1280, 720 };
int ALSA_ClientID = 0;
int ALSA_PortID = 0;

#include "android_core_input.h"
static CoreInput::Bindings const bindings = {
    {
        gamefunc_Fire, gamefunc_Jump, gamefunc_Open, gamefunc_Crouch,
        gamefunc_Inventory, gamefunc_Next_Weapon,
#ifdef EDUKE_ANDROID_VOIDSW
        gamefunc_Alt_Weapon_Mode,
#else
        gamefunc_Quick_Kick,
#endif
        MENU_SELECT, MENU_BACK, MENU_UP, MENU_DOWN, MENU_LEFT, MENU_RIGHT,
        gamefunc_Inventory_Left, gamefunc_Inventory_Right, gamefunc_Map
    },
    {
#ifdef EDUKE_ANDROID_VOIDSW
        gamefunc_Fire, gamefunc_Alt_Weapon_Mode, gamefunc_Jump, gamefunc_Crouch, gamefunc_Open, gamefunc_Run,
        -1, gamefunc_Next_Weapon, gamefunc_Previous_Weapon, -1,
        gamefunc_Inventory, gamefunc_Inventory_Left, gamefunc_Inventory_Right, gamefunc_Med_Kit,
        -1, gamefunc_Night_Vision, -1, -1, gamefunc_Map, gamefunc_Quick_Save, gamefunc_Quick_Load,
#else
        gamefunc_Fire, gamefunc_Alt_Fire, gamefunc_Jump, gamefunc_Crouch, gamefunc_Open, gamefunc_Run,
        gamefunc_Quick_Kick, gamefunc_Next_Weapon, gamefunc_Previous_Weapon, gamefunc_Last_Weapon,
        gamefunc_Inventory, gamefunc_Inventory_Left, gamefunc_Inventory_Right, gamefunc_MedKit,
        gamefunc_Jetpack, gamefunc_NightVision, gamefunc_Steroids, gamefunc_Holo_Duke, gamefunc_Map,
        gamefunc_Quick_Save, gamefunc_Quick_Load,
#endif
    },
    { gamefunc_Move_Forward, gamefunc_Move_Backward, gamefunc_Strafe_Left, gamefunc_Strafe_Right },
    MENU_DOWN, MENU_SELECT, MENU_BACK, NUMGAMEFUNCTIONS, AndroidAction
};

static CoreInput::Mode currentInputMode()
{
    int const mode = AndroidPublishedTouchMode();
    static_assert(TOUCH_SCREEN_AUTOMAP == CoreInput::AutomapTouchMode, "Java/native automap mode");
    if (mode == TOUCH_SCREEN_AUTOMAP) return CoreInput::Mode::Automap;
    if (mode == TOUCH_SCREEN_GAME) return CoreInput::Mode::Game;
    if (mode == TOUCH_SCREEN_MENU || mode == TOUCH_SCREEN_MENU_NOBACK || mode == TOUCH_SCREEN_USERMAP)
        return CoreInput::Mode::Menu;
    return CoreInput::Mode::Other;
}

extern "C" void AndroidReleaseInputs() { CoreInput::release(bindings); }

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_codex_eduke32_GameActivity_nativeGameFunctions(JNIEnv *env, jclass)
{
    jclass stringClass = env->FindClass("java/lang/String");
    if (!stringClass) return nullptr;
    jobjectArray result = env->NewObjectArray(NUMGAMEFUNCTIONS, stringClass, nullptr);
    if (!result) return nullptr;
    for (int i = 0; i < NUMGAMEFUNCTIONS; ++i)
    {
        if (!gamefunctions[i][0] || i == gamefunc_Show_Console) continue;
        jstring name = env->NewStringUTF(gamefunctions[i]);
        if (!name) return nullptr;
        env->SetObjectArrayElement(result, i, name);
        env->DeleteLocalRef(name);
    }
    return result;
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeCustomAction(JNIEnv *, jclass, jint action, jboolean down)
{
    CoreInput::route(bindings, currentInputMode(), action, down, true);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeAction(JNIEnv *, jclass, jint action, jboolean down)
{
    if (action == 18)
    {
        AndroidKeyEvent(down, SDL_SCANCODE_ESCAPE, 0);
        return;
    }
    if (action == 16 || action == 17)
    {
        AndroidKeyEvent(down, action == 16 ? SDL_SCANCODE_GRAVE : SDL_SCANCODE_BACKSPACE, 0);
        return;
    }
    CoreInput::route(bindings, currentInputMode(), action, down, false);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativePreferBigCores(JNIEnv *, jclass, jboolean enabled)
{
    androidBigPreference.store(enabled ? 1 : 0, std::memory_order_relaxed);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeMove(JNIEnv *, jclass, jfloat strafe, jfloat forward)
{
    if (currentInputMode() == CoreInput::Mode::Automap) return AndroidMove(0.f, 0.f);
    AndroidMove(strafe, forward);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeLook(JNIEnv *, jclass, jfloat yaw, jfloat pitch)
{
    if (currentInputMode() == CoreInput::Mode::Automap) return;
    AndroidLook(yaw, pitch);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeLookJoystick(JNIEnv *, jclass, jfloat yaw, jfloat pitch)
{
    if (currentInputMode() == CoreInput::Mode::Automap) return AndroidLookJoystick(0.f, 0.f);
    AndroidLookJoystick(yaw, pitch);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeReset(JNIEnv *, jclass)
{

    AndroidReleaseInputs();
    AndroidResetButtons();
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeDisplayRefreshRate(JNIEnv *, jclass, jfloat rate)
{
    if (rate >= 30.f && rate <= 240.f)
        androidDisplayRefreshRate.store(rate, std::memory_order_relaxed);
}

extern "C" JNIEXPORT jint JNICALL
Java_com_codex_eduke32_GameActivity_nativeTouchMode(JNIEnv *, jclass)
{
    return AndroidPublishedTouchMode();
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeMapZoom(JNIEnv *, jclass, jfloat scale)
{
    if (currentInputMode() == CoreInput::Mode::Automap) AndroidMapZoom(scale);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeMapPan(JNIEnv *, jclass, jfloat dx, jfloat dy)
{
    if (currentInputMode() == CoreInput::Mode::Automap) AndroidMapPan(dx, dy);
}

extern "C" JNIEXPORT void JNICALL
Java_com_codex_eduke32_GameActivity_nativeMapRotate(JNIEnv *, jclass, jfloat radians)
{
    if (currentInputMode() == CoreInput::Mode::Automap) AndroidMapRotate(radians);
}

#ifdef EDUKE_ANDROID_VOIDSW
int AndroidLaunchShadowWarrior(int argc, char **argv);
#else
static std::string AndroidFindChild(std::string const &directory, char const *name)
{
    if (directory.empty()) return {};
    DIR *dir = opendir(directory.c_str());
    if (!dir) return {};
    std::string result;
    while (dirent *entry = readdir(dir))
        if (strcasecmp(entry->d_name, name) == 0)
        {
            result = directory + "/" + entry->d_name;
            break;
        }
    closedir(dir);
    return result;
}


static bool androidEmergencyStart = false;
static int AndroidRunEngine(int argc, char const **argv)
{
    std::vector<char const *> args(argv,argv+argc);
    if(androidEmergencyStart) {
        std::ofstream config("android-emergency.cfg",std::ios::trunc);
        config << "[Setup]\nForceSetup = 0\nNoAutoLoad = 1\n[Screen Setup]\nPolymer = 0\nScreenBPP = 8\nScreenWidth = 1280\nScreenHeight = 720\n";
        config.close();
        if(!config.good()) { SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,"Cannot create emergency config");return 1; }
        // Only the disposable emergency profile is reset. Normal game settings are retained.
        unlink("android-emergency_settings.cfg");
        args.insert(args.end(),{"-usecwd","-cfg","android-emergency.cfg","-noautoload","-nosetup","-ns","-nm"});
#ifdef POLYMER
        nogl=1;
#endif
    }
    SDL_Log("Entering engine: emergency=%d argc=%d",androidEmergencyStart,(int)args.size());
    // argc excludes the required null terminator. loguru validates argv[argc]
    // before it can create an engine log; spare vector capacity is not a sentinel.
    int const engineArgc=(int)args.size();
    args.push_back(nullptr);
    int const result=eduke32_android_main(engineArgc,args.data());
    SDL_Log("Engine returned normally: exit=%d",result);
    return result;
}

static int LaunchDuke(int argc, char **argv)
{
    setenv("EDUKE32_DEMAND_IO","1",1);
    // The Activity owns this launch. Never re-read mutable launcher selections.
    if (argc < 4 || strcmp(argv[1], "-android-session") != 0)
        return 1;
    const std::string preset(argv[2]), folder(argv[3]);
    if ((preset != "duke3d" && preset != "bloodcm" && preset != "redneck" && preset != "exhumed")
        || (!folder.empty() && folder.front() != '/'))
        return 1;
    SDL_Log("Android native session preset=%s direct=%d", preset.c_str(), int(!folder.empty()));
    std::vector<char *> filtered{argv[0]};
    for(int i=4;i<argc;++i) {
        if(i>0 && !strcmp(argv[i],"-androidsafe")) androidEmergencyStart=true;
        else if(i>0 && !strcmp(argv[i],"-androidprecache")) setenv("EDUKE32_DEMAND_IO","0",1);
        else filtered.push_back(argv[i]);
    }
    argc=(int)filtered.size();
    filtered.push_back(nullptr);argv=filtered.data();
    if(androidEmergencyStart) {
        SDL_setenv("SDL_AUDIODRIVER","dummy",1);
        SDL_Log("Emergency mode: Classic, disposable config, audio off, autoload off");
    }
    if (char const *home = SDL_AndroidGetInternalStoragePath())
    {
        std::string const configDir = AndroidGameConfigDirectory();
        // Keep the bundled GeneralUser bank in app-private storage so the MIDI
        // driver can open it through the normal VFS and app upgrades preserve it.
        std::string soundFontPath = configDir + "/GeneralUser GS SoftSynth v1.44.sf2";
        bool const soundFontReady = AndroidInstallBundledSoundFont(soundFontPath.c_str());
        if (!soundFontReady) SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Could not install the bundled SoundFont");

        // Upgrade older installs once: saved cvars may still select AdLib,
        // overriding the new Android GeneralUser GS default.
        std::string gsMigrationMarker = configDir + "/android-generaluser-migrated.txt";
        std::ifstream gsMigrationCheck(gsMigrationMarker.c_str());
        if (!gsMigrationCheck.good() && soundFontReady)
        {
            std::string settingsPath = configDir + "/settings.cfg";
            struct stat settingsStat;
            bool const settingsMissing = stat(settingsPath.c_str(), &settingsStat) != 0 && errno == ENOENT;
            std::ifstream settingsInput(settingsPath.c_str());
            bool const settingsOpened = settingsInput.is_open();
            std::vector<std::string> lines;
            std::string line;
            bool sawMusicDevice = false;
            bool sawSoundFont = false;
            while (std::getline(settingsInput, line))
            {
                std::string trimmed = line;
                size_t first = trimmed.find_first_not_of(" \t");
                if (first != std::string::npos) trimmed.erase(0, first);
                if (trimmed.compare(0, 9, "mus_device") == 0)
                {
                    line = "mus_device 4";
                    sawMusicDevice = true;
                }
                else if (trimmed.compare(0, 12, "mus_sf2_bank") == 0)
                {
                    line = "mus_sf2_bank \"GeneralUser GS SoftSynth v1.44.sf2\"";
                    sawSoundFont = true;
                }
                lines.push_back(line);
            }
            if (!sawMusicDevice) lines.push_back("mus_device 4");
            if (!sawSoundFont) lines.push_back("mus_sf2_bank \"GeneralUser GS SoftSynth v1.44.sf2\"");
            bool const readComplete = (settingsOpened && settingsInput.eof() && !settingsInput.bad()) || settingsMissing;
            if (readComplete && AndroidWriteFileAtomically(settingsPath.c_str(), [&](FILE *output) {
                for (auto const &entry : lines)
                    if (fwrite(entry.data(), 1, entry.size(), output) != entry.size() || fputc('\n', output) == EOF)
                        return false;
                return true;
            }) && AndroidWriteFileAtomically(gsMigrationMarker.c_str(), [](FILE *output) {
                return fputs("done\n", output) >= 0;
            }))
                SDL_Log("GeneralUser MIDI settings migrated");
            else SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "GeneralUser MIDI migration could not be completed");
        }

        // BloodCM is an EDuke32 total conversion with its CON sources supplied
        // in the selected mod folder. Keep all generated files in its profile.
        std::string bloodcmWeaponModule;
        if (preset == "bloodcm")
        {
            char const *moduleName = "eduke-bloodcm-weapon-variants.con";
            size_t size = 0;
            if (void *data = SDL_LoadFile(moduleName, &size))
            {
                std::string path = configDir + "/" + moduleName;
                std::ofstream output(path, std::ios::binary | std::ios::trunc);
                output.write(static_cast<char const *>(data), size);
                output.close();
                SDL_free(data);
                if (output)
                    bloodcmWeaponModule = path;
            }
            if (bloodcmWeaponModule.empty())
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not load the BloodCM weapon variants module");
        }

        // SAF and local working folders resolve different paths but pass the
        // same ordered options. All strings remain alive through AndroidRunEngine.
        char const *const configName = preset == "bloodcm" ? "bloodcm-android.cfg" :
                                preset == "redneck" ? "rednukem.cfg" :
                                preset == "exhumed" ? "pcexhumed.cfg" : "eduke32.cfg";
        auto const workingArguments = [&](std::string const &cfg, char const *group, char const *script) {
            std::vector<char const *> args{"eduke32", "-usecwd", "-nosetup", "-cfg", cfg.c_str()};
            if (preset == "bloodcm")
            {
                args.insert(args.end(), {"-gamegrp", group, "-x", script, "-h", "bloodcm.def"});
                if (!bloodcmWeaponModule.empty())
                    args.insert(args.end(), {"-mx", bloodcmWeaponModule.c_str()});
            }
            for (int i = 1; i < argc; ++i) args.push_back(argv[i]);
            return args;
        };

        if (getenv("EDUKE32_SAF_READ_TREE"))
        {
            char const *profile=getenv("EDUKE32_SAF_PROFILE");
            if(!profile || !*profile)return 1;
            if(chdir(profile)!=0)return 1;
            unsetenv("DUKE3DGRP");
            std::string const cfg(configName);
            auto args = workingArguments(cfg, "BloodCM.grp", "blcons/bloodcm.con");
            if (preset == "bloodcm") g_bloodCMCompat = 1;
            return AndroidRunEngine(int(args.size()),args.data());
        }

        if (!folder.empty() && !androidEmergencyStart)
        {
            if (folder.empty() || chdir(folder.c_str()) != 0) {
                SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Game folder","Cannot access the selected working folder. Check storage permission in the launcher.",nullptr);
                return 1;
            }
            unsetenv("DUKE3DGRP");
            std::string group,script;
            if(preset=="bloodcm") {
                group=AndroidFindChild(folder,"BloodCM.grp");
                script=AndroidFindChild(AndroidFindChild(folder,"blcons"),"bloodcm.con");
                if(group.empty() || script.empty()) {
                    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"BloodCM","Game files are missing from the working folder.",nullptr);return 1;
                }
                // Group lookup expects a name in the current search directory.
                group.erase(0, folder.size() + 1);
                g_bloodCMCompat = 1;
            }
            std::string const cfg(configName);
            auto directArgs = workingArguments(cfg, group.c_str(), script.c_str());
            SDL_Log("PC working directory (read/write): %s",folder.c_str());
            return AndroidRunEngine((int)directArgs.size(),directArgs.data());
        }
        if (preset == "bloodcm")
        {
            std::ifstream folderInput((configDir + "/android-bloodcm-dir.txt").c_str());
            std::string folder;
            std::getline(folderInput, folder);
            std::string group = AndroidFindChild(folder, "BloodCM.grp");
            std::string code = AndroidFindChild(folder, "blcons");
            std::string script = AndroidFindChild(code, "bloodcm.con");
            struct stat groupStat, scriptStat;
            if (group.empty() || script.empty()
                || stat(group.c_str(), &groupStat) != 0 || groupStat.st_size <= 16
                || stat(script.c_str(), &scriptStat) != 0)
            {
                SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "BloodCM",
                    "Select the BloodCM folder using Game folder & mods in the launcher.", nullptr);
                return 1;
            }
            std::string profiles = configDir + "/presets";
            std::string profile = profiles + "/bloodcm";
            mkdir(profiles.c_str(), 0700);
            mkdir(profile.c_str(), 0700);
            // A local alias lets the VFS open the shared bank without absolute paths.
            symlink(soundFontPath.c_str(), (profile + "/generaluser.sf2").c_str());
            unsetenv("DUKE3DGRP");
            if (chdir(profile.c_str()) != 0)
            {
                SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "BloodCM",
                    "Could not open the BloodCM settings folder.", nullptr);
                return 1;
            }
            std::vector<char const *> launchArgs;
            launchArgs.reserve(argc + 13);
            launchArgs.push_back(argc > 0 ? argv[0] : "eduke32");
            launchArgs.push_back("-usecwd");
            launchArgs.push_back("-nosetup");
            launchArgs.push_back("-game_dir");
            launchArgs.push_back(folder.c_str());
            launchArgs.push_back("-gamegrp");
            std::string groupName = group.substr(folder.size() + 1);
            launchArgs.push_back(groupName.c_str());
            launchArgs.push_back("-x");
            launchArgs.push_back(script.c_str());
            if (!bloodcmWeaponModule.empty())
                launchArgs.insert(launchArgs.end(), {"-mx", bloodcmWeaponModule.c_str()});
            launchArgs.push_back("-h");
            launchArgs.push_back("bloodcm.def");
            launchArgs.push_back("-cfg");
            launchArgs.push_back("bloodcm-android.cfg");
            for (int i = 1; i < argc; ++i) launchArgs.push_back(argv[i]);
            g_bloodCMCompat = 1;
            SDL_Log("BloodCM legacy animation/projectile compatibility enabled");
            return AndroidRunEngine((int)launchArgs.size(), launchArgs.data());
        }


        std::string migrationMarker = configDir + "/android-config-migrated.txt";
        std::string gameMarker = configDir + "/android-game-dir.txt";
        std::ifstream migrationCheck(migrationMarker.c_str());
        if (!migrationCheck.good())
        {
            std::ifstream gameMarkerInput(gameMarker.c_str());
            std::string legacyGameDir;
            std::getline(gameMarkerInput, legacyGameDir);
            if (!legacyGameDir.empty())
            {
                const char *legacyFiles[][2] = {
                    { "eduke32.cfg", "eduke32.cfg" },
                    { "settings.cfg", "settings.cfg" },
                    { "eduke32_settings.cfg", "settings.cfg" }
                };
                for (auto const &file : legacyFiles)
                {
                    std::string source = legacyGameDir + "/" + file[0];
                    std::string target = configDir + "/" + file[1];
                    std::ifstream existing(target.c_str(), std::ios::binary);
                    if (!existing.good())
                    {
                        std::ifstream input(source.c_str(), std::ios::binary);
                        if (input.good())
                        {
                            std::ofstream output(target.c_str(), std::ios::binary);
                            if (output.good()) output << input.rdbuf();
                        }
                    }
                }
            }
            std::ofstream migrationDone(migrationMarker.c_str());
            migrationDone << "done\n";
        }

        // An empty folder explicitly means the built-in profile. The old
        // game marker is migration input only, never a fallback mod.
        if (chdir(configDir.c_str()) == 0)
        {
            return AndroidRunEngine(argc, const_cast<char const **>(argv));
        }
    }
    return 1;
}

#endif

extern "C" int SDL_main(int argc, char **argv)
{
#ifdef EDUKE_ANDROID_VOIDSW
    return AndroidRunGameSession("shadowwarrior", AndroidLaunchShadowWarrior, argc, argv);
#else
    return AndroidRunGameSession("duke", LaunchDuke, argc, argv);
#endif
}

void AndroidShowKeyboard(int enabled)
{
    AndroidMenuTextKeyboard(enabled != 0);
}

void AndroidToggleButtonEditor(void) {}
