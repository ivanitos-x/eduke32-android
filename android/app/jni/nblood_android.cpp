#include "android_host.h"

#include <SDL.h>
#include <SDL_system.h>
#include <jni.h>
#include <unistd.h>
#include <cstdlib>

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "compat.h"
#include "control.h"
#include "blood.h"
#include "levels.h"
#include "view.h"
#include "map2d.h"
#include "config.h"
#include "function.h"
#include "sndcards.h"
#ifdef POLYMER
#include "build.h"
#include "mdsprite.h"
#include "config.h"
#include "tile.h"

bool polymer_voxdraw(voxmodel_t *model, tspriteptr_t sprite, int voxelId);
bool polymer_voxdraw_nblood_legacy(voxmodel_t *model, tspriteptr_t sprite, int voxelId);

bool NBloodDrawPolymerVoxel(tspriteptr_t sprite)
{
    if ((unsigned)sprite->owner >= MAXSPRITES || (unsigned)sprite->picnum >= MAXTILES
        || (spriteext[sprite->owner].flags & SPREXT_NOTMD))
        return false;

    int const tile = sprite->picnum;
    bool const slab = (sprite->clipdist & TSPR_FLAGS_SLAB) != 0;
    // The DEF model namespace is distinct from the voxel-ID namespace.
    // As in Polymost, model mappings take precedence; an explicit SLAB
    // already contains a voxel ID and must not be interpreted as a tile.
    if (!slab && usemodels && mdinited)
    {
        auto const &entry = tile2model[Ptile2tile(tile, sprite->pal)];
        if (entry.framenum >= 0 && models && (unsigned)entry.modelid < (unsigned)nextmodelid)
        {
            auto *const model = models[entry.modelid];
            if (model && model != (mdmodel_t *)-1)
            {
                if (model->mdnum != 1)
                    return false; // Existing MD2/MD3 dispatch below remains responsible.
                auto posed = *sprite;
                // A DEF model ID is not an index into voxflags/voxmodels.
                return polymer_voxdraw((voxmodel_t *)model, &posed, MAXVOXELS);
            }
        }
    }

    if (!usevoxels)
        return false;
    if (slab)
        return (unsigned)tile < MAXVOXELS &&
            polymer_voxdraw_nblood_legacy(voxmodels[tile], sprite, tile);

    int voxelId = tiletovox[tile];
    int const kind = picanm[tile].extra & 7;
    if (voxelId < 0 && (kind == 6 || kind == 7) && gDetail >= 4 && !(sprite->flags & kHitagRespawn))
    {
        voxelId = voxelIndex[tile];
        if ((unsigned)voxelId >= MAXVOXELS) return false;

        auto posed = *sprite;
        posed.clipdist |= TSPR_FLAGS_SLAB;
        posed.cstat &= ~(4 | 8 | CSTAT_SPRITE_ALIGNMENT);
        posed.yoffset += picanm[tile].yofs;
        if (kind == 7)
            posed.ang = ((int)totalclock << 3) & 2047;
        return polymer_voxdraw_nblood_legacy(voxmodels[voxelId], &posed, voxelId);
    }
    return (unsigned)voxelId < MAXVOXELS && polymer_voxdraw(voxmodels[voxelId], sprite, voxelId);
}
#endif
#include "../../../source/build/include/android_core_input.h"
#include "../../../source/build/include/android_touch_input.h"

#include "../../../source/build/include/android_map_gestures.inc"

extern "C" int nblood_android_main(int argc, char *argv[]);

void NBloodAndroidMidiDefaults(int &device, char *bank, size_t capacity)
{
    if ((device != ASS_AutoDetect && device != ASS_SF2 && device != ASS_WinMM)) return;
    std::string const path = AndroidGameConfigDirectory() + "/GeneralUser GS SoftSynth v1.44.sf2";
    std::string const saved(bank);
    bool const legacy = saved == "/data/data/com.codex.eduke32.nbloodtest/files/.config/eduke32/GeneralUser GS SoftSynth v1.44.sf2"
        || saved == "/data/user/0/com.codex.eduke32.nbloodtest/files/.config/eduke32/GeneralUser GS SoftSynth v1.44.sf2"
        || saved == "/data/data/com.codex.eduke32.nbloodtest/files/nblood-generaluser.sf2"
        || saved == "/data/user/0/com.codex.eduke32.nbloodtest/files/nblood-generaluser.sf2";
    if (!saved.empty() && saved != path && !(legacy && access(bank,R_OK) != 0))
    {
        SDL_Log("NBlood MIDI bank: configured by user");
        return;
    }
    if (path.size() >= capacity) return;

    if (AndroidInstallBundledSoundFont(path.c_str()))
    {
        Bstrncpyz(bank, path.c_str(), capacity);
        device = ASS_SF2;
        SDL_Log("NBlood MIDI bank: bundled GeneralUser%s", legacy ? " (migrated)" : "");
    }
    else SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "NBlood could not install the GeneralUser MIDI bank");
}

namespace {
float touchYawSensitivity = 5.f;
float touchPitchSensitivity = 5.f;

void loadTouchSensitivity()
{
    auto const *settings = std::getenv("EDUKE32_TOUCH_SETTINGS");
    if (!settings) return;
    if (auto *file = std::fopen(settings, "r"))
    {
        float pitch, yaw, move, strafe;
        int const read = std::fscanf(file, "%f %f %f %f", &pitch, &yaw, &move, &strafe);
        std::fclose(file);
        auto const valid = [](float value) { return value >= 1.f && value <= 9.f; };
        if (read == 4 && valid(pitch) && valid(yaw) && valid(move) && valid(strafe))
        {
            touchPitchSensitivity = pitch;
            touchYawSensitivity = yaw;
        }
    }
    SDL_Log("Android touch sensitivity: turn=%.1f look=%.1f", touchYawSensitivity, touchPitchSensitivity);
}
}

static int LaunchBlood(int argc, char **argv)
{
    if ((argc != 3 && (argc != 5 || (strcmp(argv[3], "-map") != 0 && strcmp(argv[3], "-playback") != 0 &&
            (strcmp(argv[3], "-ini") != 0 || (strcmp(argv[4],"CRYPTIC.INI") && strcmp(argv[4],"BLOOD.INI")))))) || !argv[1] || !*argv[1] || !argv[2] || chdir(argv[2]) != 0)
    {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "NBlood could not open its game data directory");
        return 1;
    }
    char program[] = "nblood";
    char useCurrentDirectory[] = "-usecwd";
    // NBlood also accepts '/' as an option prefix. Attach the absolute path.
    std::string searchDirectory = std::string("-j=") + argv[1];
    char *arguments[] = {program, useCurrentDirectory, searchDirectory.data(),
                         argc == 5 ? argv[3] : nullptr, argc == 5 ? argv[4] : nullptr, nullptr};
    loadTouchSensitivity();
    if(getenv("EDUKE32_SAF_READ_TREE")){
        char *scoped[]={program,useCurrentDirectory,argc==5?argv[3]:nullptr,argc==5?argv[4]:nullptr,nullptr};
        return nblood_android_main(argc-1,scoped);
    }
    return nblood_android_main(argc, arguments);
}

namespace {
struct RegisterBloodEntry
{
    RegisterBloodEntry() { AndroidRegisterBloodEntry(LaunchBlood); }
};
const RegisterBloodEntry registerBloodEntry;
}

// Java draws touch controls above the SDL surface.
extern "C" void AndroidDrawControls() {}

namespace {
std::atomic<uint64_t> buttons{0}, pressed{0};
static_assert(NUMGAMEFUNCTIONS <= 64, "Touch action mask overflow");
constexpr uint64_t quickSave = uint64_t{1} << gamefunc_Quick_Save;
constexpr uint64_t quickLoad = uint64_t{1} << gamefunc_Quick_Load;
constexpr uint64_t quickMask = quickSave | quickLoad;
std::array<unsigned int, NUMGAMEFUNCTIONS> actionHolders{};
std::atomic<int> mode{1}, moveX{0}, moveY{0};
AndroidLookAxis lookYaw, lookPitch;
int menuMode = 3;

constexpr int customActions[] = {
    gamefunc_Weapon_Fire, gamefunc_Weapon_Special_Fire, gamefunc_Jump, gamefunc_Crouch,
    gamefunc_Open, gamefunc_Run, -1, gamefunc_Next_Weapon, gamefunc_Previous_Weapon,
    gamefunc_Last_Weapon, gamefunc_Inventory_Use, gamefunc_Inventory_Left, gamefunc_Inventory_Right,
    gamefunc_MedKit, -1, gamefunc_BeastVision, -1, -1, gamefunc_Map_Toggle,
    gamefunc_Quick_Save, gamefunc_Quick_Load, -1
};

void key(SDL_Scancode scancode, bool down)
{
    SDL_Event event{};
    event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    event.key.keysym.scancode = scancode;
    event.key.keysym.sym = SDL_GetKeyFromScancode(scancode);
    SDL_PushEvent(&event);
}

void action(int number, bool down)
{
    if (number < 0 || number >= NUMGAMEFUNCTIONS) return;
    if (down && mode.load() == CoreInput::AutomapTouchMode && number != gamefunc_Map_Toggle) return;
    if (!CoreInput::updateHolders(actionHolders[number], down)) return;
    uint64_t const mask = uint64_t{1} << number;
    if (down)
    {
        buttons.fetch_or(mask);
        pressed.fetch_or(mask);
    }
    else buttons.fetch_and(~mask);
}
}

void NBloodAndroidMenuMode(int activeMode)
{
    menuMode = activeMode == 8 ? 8 : 3;
    lookYaw.Reset();
    lookPitch.Reset();
    if (activeMode) pressed.fetch_and(~quickMask);
    mode.store(activeMode ? menuMode : !gGameStarted ? 1 : gViewMode == 4 ? 6 : 5);
}

bool NBloodAndroidIsUserMap() { return menuMode == 8; }
bool NBloodAndroidUsesTouchControls() { int const m = mode.load(); return m == 5 || m == 6; }

// ctrlGetInput can run several times before the next drawn frame calls LocalKeys.
int NBloodTakeQuickAction()
{
    auto const pending = pressed.fetch_and(~quickMask);
    return (pending & quickSave) ? 1 : (pending & quickLoad) ? 2 : 0;
}

void NBloodApplyMapGestures()
{
    gZoom = AndroidConsumeMapZoom(gZoom, 64, 4096);
    int angle = gViewMap.angle;
    int const zoom = scale(gZoom, ydim, 200) >> 3; // CViewMap::Process, then Draw
    if (AndroidConsumeMapNavigation(&gViewMap.x, &gViewMap.y, &angle, zoom, true))
    {
        gViewMap.FollowMode(0);
        gViewMap.angle = (short)angle;
    }
}

void NBloodAndroidInput(int &yaw, int &pitch)
{
    int const touchMode = gInputMode == INPUT_MODE_1 ? menuMode : gInputMode == INPUT_MODE_0 && gGameStarted ? (gViewMode == 4 ? 6 : 5) : 1;
    int const previous = mode.exchange(touchMode);
    if (previous == 6 && gViewMode != 4)
        gViewMap.FollowMode(gFollowMap);
    uint64_t const edges = touchMode == 5 ? pressed.fetch_and(quickMask) & ~quickMask : pressed.exchange(0);
    if (touchMode == 6) CONTROL_ButtonState |= edges & (uint64_t{1} << gamefunc_Map_Toggle);
    if (touchMode != 5)
    {
        lookYaw.Reset();
        lookPitch.Reset();
        return;
    }

    constexpr uint64_t continuous = (uint64_t{1} << gamefunc_Weapon_Fire)
        | (uint64_t{1} << gamefunc_Weapon_Special_Fire) | (uint64_t{1} << gamefunc_Crouch)
        | (uint64_t{1} << gamefunc_Jump) | (uint64_t{1} << gamefunc_Run);
    CONTROL_ButtonState |= (buttons.load() & continuous) | edges;
    int const x = moveX.load();
    int const y = moveY.load();
    if (x < -15) CONTROL_ButtonState |= uint64_t{1} << gamefunc_Strafe_Left;
    if (x > 15) CONTROL_ButtonState |= uint64_t{1} << gamefunc_Strafe_Right;
    if (y < -15) CONTROL_ButtonState |= uint64_t{1} << gamefunc_Move_Backward;
    if (y > 15) CONTROL_ButtonState |= uint64_t{1} << gamefunc_Move_Forward;
    yaw = lookYaw.Read(touchYawSensitivity, AndroidLookAxis::YawScale);
    pitch = lookPitch.Read(touchPitchSensitivity, AndroidLookAxis::PitchScale);
}

#define BLOOD_JNI(name) Java_com_codex_eduke32_GameActivity_##name
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeAction)(JNIEnv *, jclass, jint role, jboolean down)
{
    static constexpr int functions[] = {
        gamefunc_Weapon_Fire, gamefunc_Jump, gamefunc_Open, gamefunc_Crouch,
        gamefunc_Inventory_Use, gamefunc_Next_Weapon, -1,
        -1, -1, -1, -1, -1, -1, gamefunc_Inventory_Left, gamefunc_Inventory_Right,
        gamefunc_Map_Toggle
    };
    static constexpr SDL_Scancode keys[] = {
        SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN,
        SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN,
        SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_GRAVE, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_ESCAPE
    };
    if (down && mode.load() == CoreInput::AutomapTouchMode && !CoreInput::automapAction(role)) return;
    if (role >= 7 && role <= 18 && keys[role - 7] != SDL_SCANCODE_UNKNOWN)
        key(keys[role - 7], down);
    else if (role >= 0 && role < 16)
        action(functions[role], down);
}

extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeCustomAction)(JNIEnv *, jclass, jint number, jboolean down)
{
    if (number >= 256)
        action(number - 256, down);
    else if (number >= 0 && number < static_cast<int>(sizeof(customActions) / sizeof(customActions[0])))
        action(customActions[number], down);
}
extern "C" JNIEXPORT jobjectArray JNICALL BLOOD_JNI(nativeGameFunctions)(JNIEnv *env, jclass)
{
    auto type = env->FindClass("java/lang/String");
    if (!type) return nullptr;
    auto result = env->NewObjectArray(NUMGAMEFUNCTIONS, type, nullptr);
    env->DeleteLocalRef(type);
    for (int i = 0; result && i < NUMGAMEFUNCTIONS && !env->ExceptionCheck(); ++i)
    {
        char const *binding = gamefunctions[i];
        switch (i)
        {
            case gamefunc_Weapon_Fire: binding = "Fire"; break;
            case gamefunc_Weapon_Special_Fire: binding = "Alt_Fire"; break;
            case gamefunc_Inventory_Use: binding = "Inventory"; break;
            case gamefunc_Map_Toggle: binding = "Map"; break;
            default: break;
        }
        auto name = env->NewStringUTF(binding);
        if (!name) break;
        env->SetObjectArrayElement(result, i, name);
        env->DeleteLocalRef(name);
    }
    return result;
}
extern "C" JNIEXPORT jint JNICALL BLOOD_JNI(nativeTouchMode)(JNIEnv *, jclass) { return mode.load(); }
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeMove)(JNIEnv *, jclass, jfloat x, jfloat y)
{
    if (mode.load() == CoreInput::AutomapTouchMode) x = y = 0.f;
    moveX.store(std::lround(x * 100));
    moveY.store(std::lround(y * 100));
}
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeLook)(JNIEnv *, jclass, jfloat x, jfloat y)
{
    if (mode.load() == CoreInput::AutomapTouchMode) return;
    lookYaw.AddRelative(-x);
    lookPitch.AddRelative(y);
}
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeLookJoystick)(JNIEnv *, jclass, jfloat x, jfloat y)
{
    if (mode.load() == CoreInput::AutomapTouchMode || (x == 0.f && y == 0.f))
    {
        lookYaw.Reset();
        lookPitch.Reset();
    }
    else
    {
        lookYaw.SetStick(-x);
        lookPitch.SetStick(y);
    }
}
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeReset)(JNIEnv *, jclass)
{
    AndroidResetMapGestures();
    actionHolders.fill(0);
    buttons.store(0);
    pressed.store(0);
    moveX.store(0);
    moveY.store(0);
    lookYaw.Reset();
    lookPitch.Reset();
}
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativePreferBigCores)(JNIEnv *, jclass, jboolean) {}
static std::atomic<float> bloodDisplayHz{0.f};
extern "C" double AndroidGetDisplayRefreshRate() { return bloodDisplayHz.load(std::memory_order_relaxed); }
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeDisplayRefreshRate)(JNIEnv *, jclass, jfloat hz)
{
    if (hz >= 30.f && hz <= 1000.f) bloodDisplayHz.store(hz, std::memory_order_relaxed);
}
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeMapZoom)(JNIEnv *, jclass, jfloat factor) { if (mode.load() == CoreInput::AutomapTouchMode) AndroidMapZoom(factor); }
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeMapPan)(JNIEnv *, jclass, jfloat dx, jfloat dy) { if (mode.load() == CoreInput::AutomapTouchMode) AndroidMapPan(dx, dy); }
extern "C" JNIEXPORT void JNICALL BLOOD_JNI(nativeMapRotate)(JNIEnv *, jclass, jfloat radians) { if (mode.load() == CoreInput::AutomapTouchMode) AndroidMapRotate(radians); }
