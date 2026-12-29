#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <string>

#ifdef _MSC_VER
#define __attribute__(value)
#define Bstrcasecmp _stricmp
#else
#include <strings.h>
#define Bstrcasecmp strcasecmp
#endif

namespace fs = std::filesystem;
#define Bsnprintf snprintf
#define Bstrncpyz(dst, src, size) snprintf(dst, size, "%s", src)
#define BMAX_PATH 256
#define G_ModDirSnprintf(dst, cap, fmt, slot) (snprintf(dst, cap, fmt, slot) >= int(cap)-1)

static std::string absolutePath(const fs::path &path)
{
    return fs::absolute(path).relative_path().generic_string().insert(0, "/");
}

static void environment(const char *key, const char *value)
{
#ifdef _WIN32
    assert(_putenv_s(key, value) == 0);
#else
    assert((*value ? setenv(key, value, 1) : unsetenv(key)) == 0);
#endif
}

static constexpr short BYTEVERSION = 42;
static struct { char zName[BMAX_PATH]; } selected, *pINISelected = &selected;
static struct GAMEOPTIONS {
    int nSaveGameSlot;
    char szUserGameName[BMAX_PATH], zLevelName[BMAX_PATH], szSaveGameName[BMAX_PATH];
} gSaveGameOptions[10];
static char strRestoreGameStrings[10][16];
static GAMEOPTIONS writingOptions;
static int pathsearchmode;
static FILE *reader;

static int kopen4load(const char *path, int)
{
    assert(!reader && pathsearchmode == 1);
    auto local = strncmp(path, "saf://", 6) == 0 ? std::string("tree/") + (path+6) : path;
    reader = fopen(local.c_str(), "rb");
    return reader ? 1 : -1;
}

static bool kread_and_test(int, void *data, size_t bytes) { return fread(data, 1, bytes, reader) != bytes; }
static void kclose(int) { assert(fclose(reader) == 0); reader = nullptr; }
static uint32_t Bcrc32(const char *data, size_t count, int)
{
    // Distinct deterministic values for synthetic headers. Production uses the engine CRC.
    uint32_t value = 0;
    for (size_t i = 0; i < count; ++i) value = value * 31 + unsigned(data[i]);
    return value;
}

static void UpdateSavedInfo(int slot)
{
    strcpy(strRestoreGameStrings[slot], gSaveGameOptions[slot].szUserGameName);
}

struct LoadSave {
    static FILE *hSFile;
    static LoadSave head;
    LoadSave *next;
    static void SaveGame(char *) { assert(false); }
    void Save() const {
        int const id = 0x5653424e;
        uint32_t const campaign = Bcrc32(selected.zName, BMAX_PATH, 0);
        assert(fwrite(&id, sizeof(id), 1, hSFile) == 1);
        assert(fwrite(&BYTEVERSION, sizeof(BYTEVERSION), 1, hSFile) == 1);
        assert(fwrite(&campaign, sizeof(campaign), 1, hSFile) == 1);
        assert(fwrite(&writingOptions, sizeof(writingOptions), 1, hSFile) == 1);
    }
};
FILE *LoadSave::hSFile;
static LoadSave serializer{&LoadSave::head};
LoadSave LoadSave::head{&serializer};

#include "android/app/jni/nblood_scoped_saves.inc"

static void campaign(const char *ini) { selected = {}; strcpy(selected.zName, ini); }
static void legacy(const fs::path &file, int slot, const char *label)
{
    writingOptions = {};
    writingOptions.nSaveGameSlot = slot;
    strcpy(writingOptions.szUserGameName, label);
    LoadSave::hSFile = fopen(file.string().c_str(), "wb");
    assert(LoadSave::hSFile);
    serializer.Save();
    assert(fclose(LoadSave::hSFile) == 0);
    LoadSave::hSFile = nullptr;
}

static void checkBloodSaves()
{
    fs::create_directories("tree/nblood-android");
    fs::create_directory("blood-profile");
    environment("EDUKE32_SAF_PROFILE", absolutePath("blood-profile").c_str());
    campaign("BLOOD.INI");
    legacy("blood-profile/game0003.sav", 3, "Blood old");
    legacy("tree/nblood-android/game0004.sav", 8, "wrong slot");
    campaign("CRYPTIC.INI");
    legacy("tree/nblood-android/game0003.sav", 3, "Cryptic old");
    char path[BMAX_PATH];
    assert(NBloodMenuSavePath(path, sizeof(path), 3, false));
    assert(strcmp(path, "saf://nblood-android/game0003.sav") == 0);
    assert(NBloodLoadScopedSaveHeaders());
    assert(strcmp(strRestoreGameStrings[3], "Cryptic old") == 0 && !strRestoreGameStrings[4][0]);

    for (auto ini : {"CRYPTIC.INI", "BLOOD.INI"}) {
        campaign(ini);
        assert(NBloodMenuSavePath(path, sizeof(path), 3, true));
        strcpy(writingOptions.szUserGameName, ini);
        assert(NBloodWriteMenuSave(path));
    }
    assert(fs::exists("blood-profile/game0003.sav"));
    for (auto ini : {"CRYPTIC.INI", "BLOOD.INI", "CRYPTIC.INI"}) {
        campaign(ini);
        gSaveGameOptions[3] = {};
        memset(strRestoreGameStrings, 0, sizeof(strRestoreGameStrings));
        assert(NBloodLoadScopedSaveHeaders());
        assert(strcmp(strRestoreGameStrings[3], ini) == 0 && pathsearchmode == 0);
        assert(NBloodMenuSavePath(path, sizeof(path), 3, false));
        assert(strstr(path, "nblood-") && strcmp(path, gSaveGameOptions[3].szSaveGameName) == 0);
    }
    assert(!NBloodMenuSavePath(path, sizeof(path), -1, true));
    assert(!NBloodMenuSavePath(path, 3, 3, true));
    assert(!NBloodMenuSavePath(path, sizeof(path), 4, false));
    assert(fclose(fopen("blood-profile/nblood-cryptic-03.sav", "wb")) == 0);
    assert(NBloodLoadScopedSaveHeaders());
    assert(strcmp(strRestoreGameStrings[3], "Cryptic old") == 0);
    fs::create_directory("blood-profile/nblood-cryptic-07.sav");
    assert(NBloodMenuSavePath(path, sizeof(path), 7, true) && !NBloodWriteMenuSave(path));
    for (auto &entry : fs::directory_iterator("blood-profile"))
        assert(entry.path().string().find(".tmp.") == std::string::npos);
}

using MFILE_READ = int;
#define MOPEN_READ_ERR -1
#define MOPEN_WRITE_ERR nullptr
#define MOPEN_READ(path) kopen4load(path, 0)
#define MOPEN_WRITE(path) fopen(path, "wb")
#define MCLOSE_READ(file) kclose(file)
#define MCLOSE_WRITE(file) fclose(file)
#define MREAD(data, size, count, file) fread(data, size, count, reader)
#define ARRAY_SIZE(array) (sizeof(array)/sizeof(*array))
#define Bmemcpy memcpy
static constexpr int GameVersion = 20;
static char SaveGameDescr[10][80];
static int Player[1], myconnectindex;
static bool writeFails;
static void CON_Message(const char *) { assert(writeFails); }
static void PutStringInfo(int *, const char *) { assert(!writeFails); }
static void Saveable_Init() {}
static bool buildvfs_exists(const char *path) { return fs::exists(path); }
static short ScreenLoadSaveSetup() { return 123; }
static void ScreenLoad(int) {}
static bool WriteSaveGame(FILE *file, short slot)
{
    assert(fwrite(&GameVersion, sizeof(GameVersion), 1, file) == 1);
    assert(fwrite(SaveGameDescr[slot], sizeof(SaveGameDescr[slot]), 1, file) == 1);
    short const level = 4, skill = 2;
    assert(fwrite(&level, sizeof(level), 1, file) == 1);
    assert(fwrite(&skill, sizeof(skill), 1, file) == 1);
    return !writeFails;
}

#define __ANDROID__ 1
#include "sw_slots.inc"

static void checkShadowSaves()
{
    fs::create_directories("shadow/addons/wanton");
    fs::create_directories("shadow/addons/dragon");
    for (auto profile : {"shadow", "shadow/addons/wanton", "shadow/addons/dragon"}) {
        environment("EDUKE32_SAF_PROFILE", absolutePath(profile).c_str());
        strcpy(SaveGameDescr[0], profile);
        assert(SaveGame(0) == 0);
    }
    for (auto profile : {"shadow", "shadow/addons/dragon", "shadow/addons/wanton", "shadow"}) {
        environment("EDUKE32_SAF_PROFILE", absolutePath(profile).c_str());
        strcpy(SaveGameDescr[0], "failed replacement");
        writeFails = true;
        assert(SaveGame(0) == -1);
        writeFails = false;
        char description[80]{};
        short level = -1, skill = -1;
        assert(LoadGameFullHeader(0, description, &level, &skill) == 123);
        assert(strcmp(description, profile) == 0 && level == 4 && skill == 2);
        memset(description, 0, sizeof(description));
        LoadGameDescr(0, description);
        assert(strcmp(description, profile) == 0 && pathsearchmode == 0);
        for (auto &entry : fs::directory_iterator(profile))
            assert(entry.path().string().find(".tmp.") == std::string::npos);
    }
    assert(fclose(fopen("shadow/game1.sav", "wb")) == 0);
    char description[80] = "untouched";
    short level = -1, skill = -1;
    assert(LoadGameFullHeader(1, description, &level, &skill) == -1);
    assert(strcmp(description, "untouched") == 0 && level == -1 && skill == -1);
    assert(SaveGame(-1) == -1 && OpenSaveSlot(10) == MOPEN_READ_ERR);
}

constexpr int MAXSPRITES = 4, MAXTILES = 800, MAXVOXELS = 32;
constexpr int SPREXT_NOTMD = 1, TSPR_FLAGS_SLAB = 2, CSTAT_SPRITE_ALIGNMENT = 48;
struct Sprite { int owner, picnum, pal, clipdist, cstat, z, yoffset; };
using tspriteptr_t = Sprite *;
static struct { int flags; } spriteext[MAXSPRITES];
static struct { int Voxel; } aVoxelArray[MAXTILES];
static struct { bool Voxels; } gs{true};
static int tiletovox[MAXTILES];
static bool usevoxels = true, usemodels = true;
static int modelTile = -1, draws;
static bool mesh = true, *voxmodels[MAXVOXELS];
static Sprite posed;
static int md_tilehasmodel(int tile, int) { return tile == modelTile ? 1 : -1; }
static bool polymer_voxdraw_sw_legacy(bool *model, tspriteptr_t sprite, int voxelId)
{
    assert(voxelId == 7);
    ++draws;
    posed = *sprite;
    return model && *model;
}

#include "sw_voxels.inc"
#include "sw_voxel_yaw.inc"

static void checkShadowVoxelYaw()
{
    double const pi = std::acos(-1.0);
    for (int angle : {0, 256, 512, 1024, 1536, 2047})
        for (int offset : {-137, 0, 319})
            for (bool wall : {false, true})
                for (int xflip : {-1, 1})
                    for (int yflip : {-1, 1}) {
                        double const scale = swLegacyVoxelXRepeat(39, wall) / 4.0;
                        assert(scale == (wall ? 48 : 39) / 4.0);
                        // An off-center, asymmetric voxel relative to its pivot.
                        double const x = (7.25 - 2.0) * scale * xflip;
                        double const y = (1.25 - 4.0) * scale;
                        double const z = (9.0 - 5.5) * yflip;
                        double const classic = (angle + 1536 + offset) * pi / 1024.0;
                        double const buildX = 113 + x * std::cos(classic) - y * std::sin(classic);
                        double const buildY = -59 + x * std::sin(classic) + y * std::cos(classic);
                        double const yaw = swLegacyVoxelYaw(angle, offset) * pi / 180.0;
                        double const glX = -59 - x * std::cos(yaw) - y * std::sin(yaw);
                        double const glZ = -113 + x * std::sin(yaw) - y * std::cos(yaw);
                        assert(std::abs(buildY - glX) < 1e-8);
                        assert(std::abs(-buildX - glZ) < 1e-8);
                        // Y rotation leaves the existing vertical basis and pivot unchanged.
                        assert(63 - z == -(z * 16 - 63 * 16) / 16);
                    }
}

static void checkShadowVoxels()
{
    for (int tile = 0; tile < MAXTILES; ++tile) { aVoxelArray[tile].Voxel = -1; tiletovox[tile] = -1; }
    Sprite sprite{1, 61, 5, 8, 128 | 8 | 4 | 16, -500, 5};
    Sprite const fallback = sprite;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 60));
    aVoxelArray[60].Voxel = MAXVOXELS;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 60));
    aVoxelArray[60].Voxel = 7;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, -1));
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 60) && draws == 1);
    voxmodels[7] = &mesh;
    assert(SW_DrawPolymerLegacyVoxel(&sprite, 60) && draws == 2);
    assert(posed.picnum == 60 && posed.clipdist == (8 | TSPR_FLAGS_SLAB));
    assert(posed.cstat == (128 | 8 | 4) && posed.z == -500 && posed.yoffset == 5);
    gs.Voxels = false;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 60));
    aVoxelArray[764].Voxel = 7;
    assert(SW_DrawPolymerLegacyVoxel(&sprite, 764));
    usevoxels = false;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 764));
    usevoxels = gs.Voxels = true;
    spriteext[1].flags = SPREXT_NOTMD;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 60));
    spriteext[1].flags = 0;
    modelTile = 60;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 60));
    modelTile = 61;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 60));
    modelTile = -1;
    tiletovox[61] = 2;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 60));
    tiletovox[61] = -1;
    sprite.clipdist |= TSPR_FLAGS_SLAB;
    assert(!SW_DrawPolymerLegacyVoxel(&sprite, 60));
    sprite.clipdist = fallback.clipdist;
    assert(draws == 3 && memcmp(&sprite, &fallback, sizeof(sprite)) == 0);
}

int main()
{
    environment("EDUKE32_SAF_READ_TREE", "fixture");
    checkBloodSaves();
    checkShadowSaves();
    checkShadowVoxels();
    checkShadowVoxelYaw();
    puts("Synthetic Blood/Cryptic and SW save routing, atomic failure and SW voxel dispatch passed");
}
