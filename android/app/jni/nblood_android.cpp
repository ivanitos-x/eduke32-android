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
#include "mmulti.h"
#include "controls.h"
#include "demo.h"
#include "player.h"
#include "db.h"
#include "nblood_touch_move.h"
#ifdef NOONE_EXTENSIONS
#include "nnexts.h"
#endif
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
#include "../../../source/build/include/android_touch_settings.h"
#include "../../../source/build/include/android_sdl_key_event.h"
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
CoreInput::TouchSettingsOwner touchSettings;

void loadTouchSensitivity()
{
    touchSettings.open(std::getenv("EDUKE32_TOUCH_SETTINGS"), CoreInput::Settings{});
    auto const settings = touchSettings.snapshot();
    SDL_Log("Android touch sensitivity: turn=%.1f look=%.1f run=%.1f strafe=%.1f", settings.axes.yaw,
        settings.axes.pitch, settings.axes.forward, settings.axes.strafe);
}

float touchAxisValue(CoreInput::Settings const &axes, int axis)
{
    switch (static_cast<CoreInput::TouchAxis>(axis))
    {
        case CoreInput::TouchAxis::Forward: return axes.forward;
        case CoreInput::TouchAxis::Strafe: return axes.strafe;
        case CoreInput::TouchAxis::Pitch: return axes.pitch;
        case CoreInput::TouchAxis::Yaw: return axes.yaw;
    }
    return 5.f;
}
}

__attribute__((visibility("hidden"))) int NBloodTouchGetStep(int axis)
{
    return CoreInput::touchSliderIndex(touchAxisValue(touchSettings.snapshot().axes, axis));
}

__attribute__((visibility("hidden"))) int NBloodTouchSetStep(int axis, int step)
{
    if (unsigned(axis) <= unsigned(CoreInput::TouchAxis::Yaw) && unsigned(step) < CoreInput::TouchSliderSteps)
    {
        float const expected = 1.f + .5f * step;
        if (touchAxisValue(touchSettings.snapshot().axes, axis) != expected)
            touchSettings.setStep(static_cast<CoreInput::TouchAxis>(axis), step);
    }
    return NBloodTouchGetStep(axis);
}

__attribute__((visibility("hidden"))) bool NBloodTouchGetInvert()
{
    return touchSettings.snapshot().inverted(gMouseAimingFlipped != 0);
}

__attribute__((visibility("hidden"))) bool NBloodTouchSetInvert(bool invert)
{
    if (NBloodTouchGetInvert() != invert)
        touchSettings.setInvert(invert ? CoreInput::TouchInvert::Inverted : CoreInput::TouchInvert::Normal);
    return NBloodTouchGetInvert();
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
static_assert(NUMGAMEFUNCTIONS <= 64, "Touch action mask overflow");
constexpr uint64_t quickSave = uint64_t{1} << gamefunc_Quick_Save;
constexpr uint64_t quickLoad = uint64_t{1} << gamefunc_Quick_Load;
constexpr uint64_t quickMask = quickSave | quickLoad;
std::array<unsigned int, NUMGAMEFUNCTIONS> actionHolders{};
std::atomic<int> mode{1};
// Preserve the exact old threshold decisions for demos/network input only.
std::atomic<unsigned> legacyMoveDirections{0};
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
    AndroidPushKeyEvent(down, scancode);
}

void action(int number, bool down)
{
    if (number < 0 || number >= NUMGAMEFUNCTIONS) return;
    if (down && mode.load() == CoreInput::AutomapTouchMode && number != gamefunc_Map_Toggle) return;
    if (!CoreInput::updateHolders(actionHolders[number], down)) return;
    CoreInput::button(number, down);
}
}

void NBloodAndroidMenuMode(int activeMode)
{
    menuMode = activeMode == 8 ? 8 : 3;
    lookYaw.Reset();
    lookPitch.Reset();
    if (activeMode) CoreInput::consumePressed(quickMask);
    mode.store(activeMode ? menuMode : !gGameStarted ? 1 : gViewMode == 4 ? 6 : 5);
}

bool NBloodAndroidIsUserMap() { return menuMode == 8; }
bool NBloodAndroidUsesTouchControls() { int const m = mode.load(); return m == 5 || m == 6; }

// ctrlGetInput can run several times before the next drawn frame calls LocalKeys.
int NBloodTakeQuickAction()
{
    auto const pending = CoreInput::consumePressed(quickMask);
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

namespace {
bool usesTickMovement()
{
    return numplayers == 1 && gGameOptions.nGameType == kGameTypeSinglePlayer
        && !gDemo.at0 && !gDemo.at1;
}
}

// Applied only to the fresh FIFO entry; the caller restores the native sample
// before processing the frame, including when several ticks catch up together.
void NBloodAndroidApplyTickMovement(GINPUT &input)
{
    if (!usesTickMovement() || !gGameStarted || gPaused || gInputMode != INPUT_MODE_0
        || mode.load() != 5 || gViewMode == 4) return;
#ifdef NOONE_EXTENSIONS
    if (gModernMap && gMe)
    {
        XSPRITE *pXSpr = gMe->pXSprite;
        if (isCameraSprite(gMe->pSprite))
            pXSpr = gPlayer[gMe->nPlayer].pXSprite;
        if (pXSpr->sysData1 & kInputDisableAll) return;
    }
#endif
    float side, forward;
    CoreInput::movement(&side, &forward);
    CoreInput::scaleTouchMovement(side, forward, touchSettings.snapshot().axes);
    auto const mixed = NBloodTouchMove::mix(input.forward, input.strafe,
        side, forward, input.syncFlags.run);
    input.forward = mixed.forward;
    input.strafe = mixed.strafe;
}

void NBloodAndroidInput(int &yaw, int &pitch)
{
    int const touchMode = gInputMode == INPUT_MODE_1 ? menuMode : gInputMode == INPUT_MODE_0 && gGameStarted ? (gViewMode == 4 ? 6 : 5) : 1;
    int const previous = mode.exchange(touchMode);
    if (previous == 6 && gViewMode != 4)
        gViewMap.FollowMode(gFollowMap);
    uint64_t const edges = CoreInput::consumePressed(touchMode == 5 ? ~quickMask : ~uint64_t{0});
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
    CONTROL_ButtonState |= (CoreInput::held() & continuous) | edges;
    if (!usesTickMovement())
    {
        unsigned const directions = legacyMoveDirections.load();
        if (directions & NBloodTouchMove::Left) CONTROL_ButtonState |= uint64_t{1} << gamefunc_Strafe_Left;
        if (directions & NBloodTouchMove::Right) CONTROL_ButtonState |= uint64_t{1} << gamefunc_Strafe_Right;
        if (directions & NBloodTouchMove::Back) CONTROL_ButtonState |= uint64_t{1} << gamefunc_Move_Backward;
        if (directions & NBloodTouchMove::Forward) CONTROL_ButtonState |= uint64_t{1} << gamefunc_Move_Forward;
    }
    auto const settings = touchSettings.snapshot();
    yaw = lookYaw.Read(settings.axes.yaw, AndroidLookAxis::YawScale, settings.axes.yaw / 5.f);
    pitch = lookPitch.Read(settings.axes.pitch, AndroidLookAxis::PitchScale, settings.axes.pitch / 5.f);
    if (!settings.inverted(gMouseAimingFlipped != 0)) pitch = -pitch;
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
    if (!std::isfinite(x) || !std::isfinite(y)) return;
    CoreInput::move(x, y);
    legacyMoveDirections.store(NBloodTouchMove::legacyDirections(x, y));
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
    CoreInput::resetButtons();
    CoreInput::move(0.f, 0.f);
    legacyMoveDirections.store(0);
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
