#include "../../../source/build/include/android_atomic_file.h"
#include "../../../source/build/include/android_save_profile.h"

static const char *NBloodScopedCampaign()
{
    if (!AndroidScopedSaveProfileActive() || !pINISelected) return nullptr;
    if (!Bstrcasecmp(pINISelected->zName, "BLOOD.INI")) return "blood";
    if (!Bstrcasecmp(pINISelected->zName, "CRYPTIC.INI")) return "cryptic";
    return nullptr;
}

static bool NBloodReadSaveHeader(const char *path, int slot, GAMEOPTIONS &options)
{
    int const previousMode = pathsearchmode;
    pathsearchmode = 1;
    int const file = kopen4load(path, 0);
    pathsearchmode = previousMode;
    if (file < 0) return false;

    int id;
    short version;
    uint32_t campaign;
    bool const valid = !kread_and_test(file, &id, sizeof(id)) && id == 0x5653424e &&
        !kread_and_test(file, &version, sizeof(version)) && version == BYTEVERSION &&
        !kread_and_test(file, &campaign, sizeof(campaign)) && campaign == Bcrc32(pINISelected->zName, BMAX_PATH, 0) &&
        !kread_and_test(file, &options, sizeof(options)) && options.nSaveGameSlot == slot;
    kclose(file);
    return valid;
}

static bool NBloodFindScopedSave(char *path, size_t capacity, int slot, GAMEOPTIONS &options)
{
    const char *campaign = NBloodScopedCampaign();
    if (!campaign || unsigned(slot) >= 10) return false;
    const char *profile = getenv("EDUKE32_SAF_PROFILE");
    char name[32];
    Bsnprintf(name, sizeof(name), "nblood-%s-%02d.sav", campaign, slot);
    if (!AndroidSaveProfileFile(path, capacity, profile, name)) return false;
    if (NBloodReadSaveHeader(path, slot, options)) return true;

    // Old slots remain readable only when the save header identifies this INI.
    Bsnprintf(name, sizeof(name), "game00%02d.sav", slot);
    if (!AndroidSaveProfileFile(path, capacity, profile, name)) return false;
    if (NBloodReadSaveHeader(path, slot, options)) return true;
    for (const char *directory : {"nblood-android/", ""})
    {
        int const length = Bsnprintf(path, capacity, "saf://%s%s", directory, name);
        if (length >= 0 && size_t(length) < capacity && NBloodReadSaveHeader(path, slot, options)) return true;
    }
    return false;
}

__attribute__((visibility("hidden")))
bool NBloodMenuSavePath(char *path, size_t capacity, int slot, bool writing)
{
    if (unsigned(slot) >= 10) return false;
    const char *campaign = NBloodScopedCampaign();
    if (!campaign) return !G_ModDirSnprintf(path, capacity, "game00%02d.sav", slot);
    if (!writing)
    {
        GAMEOPTIONS header{};
        return NBloodFindScopedSave(path, capacity, slot, header);
    }
    char name[32];
    Bsnprintf(name, sizeof(name), "nblood-%s-%02d.sav", campaign, slot);
    return AndroidSaveProfileFile(path, capacity, getenv("EDUKE32_SAF_PROFILE"), name);
}

__attribute__((visibility("hidden")))
bool NBloodWriteMenuSave(char *path)
{
    if (!NBloodScopedCampaign())
    {
        LoadSave::SaveGame(path);
        return true;
    }
    return AndroidWriteFileAtomically(path, [](FILE *file) {
        LoadSave::hSFile = file;
        for (auto *item = LoadSave::head.next; item != &LoadSave::head; item = item->next)
            item->Save();
        LoadSave::hSFile = nullptr;
        return true;
    });
}

static bool NBloodLoadScopedSaveHeaders()
{
    if (!NBloodScopedCampaign()) return false;
    for (int slot = 0; slot < 10; ++slot)
    {
        char path[BMAX_PATH];
        GAMEOPTIONS header{};
        if (!NBloodFindScopedSave(path, sizeof(path), slot, header)) continue;
        header.szUserGameName[sizeof(strRestoreGameStrings[slot])-1] = '\0';
        header.zLevelName[sizeof(header.zLevelName)-1] = '\0';
        Bstrncpyz(header.szSaveGameName, path, sizeof(header.szSaveGameName));
        gSaveGameOptions[slot] = header;
        UpdateSavedInfo(slot);
    }
    return true;
}
