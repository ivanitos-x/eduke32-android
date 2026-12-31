#include "android_atomic_file.h"
#include "android_user_options.h"
#include <initializer_list>

// These entries describe the player's presentation and input. The renderer mode
// comes from the launcher, and game resources, rules and passwords stay local.
static bool SW_UserConfigEntry(char const *section, char const *entry)
{
    auto listed = [entry](std::initializer_list<char const *> keys) {
        for (auto const *key : keys) if (!Bstrcasecmp(entry, key)) return true;
        return false;
    };
    if (!Bstrcasecmp(section, "Screen Setup"))
        return listed({"YShearing", "PolymerLights", "PolymerLightCount", "PolymerShadows", "PolymerShadowCount",
                       "PolymerShadowResolution", "FPSCounter", "MaxFPS", "MaxRefreshFreq", "GLTextureMode",
                       "GLAnisotropy", "GLUseTextureCompr"});
    if (!Bstrcasecmp(section, "Sound Setup"))
        return listed({"FXToggle", "MusicToggle", "FXDevice", "MusicDevice", "FXVolume", "MusicVolume",
                       "NumVoices", "NumChannels", "NumBits", "MixRate", "ReverseStereo"});
    if (!Bstrcasecmp(section, "Controls") || !Bstrcasecmp(section, "KeyDefinitions")) return true;
#define SW_OPTION_NAME(field) #field,
    return !Bstrcasecmp(section, "Options") && listed({ SW_SHARED_USER_OPTIONS(SW_OPTION_NAME) });
#undef SW_OPTION_NAME
}

template <class Visit>
static bool SW_VisitConfig(int source, bool shared, Visit visit)
{
    if (source < 0) return true;
    for (int i = 0, sections = SCRIPT_NumberSections(source); i < sections; ++i)
    {
        auto const *section = SCRIPT_Section(source, i);
        for (int j = 0, entries = SCRIPT_NumberEntries(source, section); j < entries; ++j)
        {
            auto const *entry = SCRIPT_Entry(source, section, j);
            if (SW_UserConfigEntry(section, entry) == shared && !visit(section, entry, SCRIPT_GetRaw(source, section, entry)))
                return false;
        }
    }
    return true;
}

static void SW_CopyConfig(int destination, int source, bool shared)
{
    SW_VisitConfig(source, shared, [destination](char const *section, char const *entry, char const *value) {
        SCRIPT_PutRaw(destination, section, entry, value);
        return true;
    });
}

static int SW_LoadUserConfigFile(char const *path)
{
    struct Bstat info;
    if (Bstat(path, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size <= 0 || info.st_size > 1024 * 1024)
        return -1;
    return SCRIPT_Load(path);
}

static std::string SW_UserConfigPath;
static int SW_LegacyUserConfig = -1;
static bool SW_HasSharedFrameLimit = false;
static int32_t SW_SharedFrameLimit = 0;

// Only a complete, supported value from the shared owner may supersede
// an old campaign-local generated cvar. Keep the legacy parser/fallback
// unchanged if this particular preference is missing or malformed.
static bool SW_ParseSharedFrameLimit(char const *raw, int32_t &rate)
{
    if (!raw) return false;
    while (*raw == ' ' || *raw == '\t') ++raw;
    int base = 10;
    bool negative = false;
    if (raw[0] == '0' && raw[1] == 'x') { raw += 2; base = 16; }
    else if (*raw == '+' || *raw == '-') { negative = *raw == '-'; ++raw; }
    int magnitude = 0;
    char const *begin = raw;
    for (;; ++raw)
    {
        int const digit = *raw >= '0' && *raw <= '9' ? *raw - '0'
                        : *raw >= 'a' && *raw <= 'f' ? *raw - 'a' + 10
                        : *raw >= 'A' && *raw <= 'F' ? *raw - 'A' + 10 : -1;
        if (digit < 0 || digit >= base) break;
        if (magnitude > (1000 - digit) / base) return false;
        magnitude = magnitude * base + digit;
    }
    if (raw == begin) return false;
    while (*raw == ' ' || *raw == '\t') ++raw;
    // -2, -1, and 0 retain their exact native meaning; positive bounds
    // match the engine frame-limit cvar's effective values.
    int const value = negative ? -magnitude : magnitude;
    if (*raw || !(value == -2 || value == -1 || value == 0 || (value >= 30 && value <= 1000)))
        return false;
    rate = value;
    return true;
}

static bool SW_ApplySharedFrameLimit(int32_t &rate)
{
    if (!SW_HasSharedFrameLimit) return false;
    rate = SW_SharedFrameLimit;
    return true;
}

static int SW_ApplyUserConfig(int campaign, char const *profile, char const *home)
{
    if (SW_LegacyUserConfig >= 0) SCRIPT_Free(SW_LegacyUserConfig);
    SW_LegacyUserConfig = -1;
    SW_UserConfigPath.clear();
    SW_HasSharedFrameLimit = false;
    if (!profile || profile[0] != '/' || !home || home[0] != '/') return campaign;

    SW_UserConfigPath = std::string(home) + "/.config/eduke32/voidsw-user.cfg";
    int const legacy = SCRIPT_Init("original campaign preference entries");
    if (legacy < 0) { SW_UserConfigPath.clear(); return campaign; }
    SW_LegacyUserConfig = legacy;
    SW_CopyConfig(legacy, campaign, true);

    int shared = SW_LoadUserConfigFile(SW_UserConfigPath.c_str());
    int reset = 0;
    if (shared >= 0 && !SCRIPT_GetNumber(shared, "Android", "ResetUserPreferences", &reset) && reset == 1)
    {
        int const defaults = SCRIPT_Init("reset campaign settings");
        if (defaults >= 0)
        {
            SW_CopyConfig(defaults, campaign, false);
            if (campaign >= 0) SCRIPT_Free(campaign);
            campaign = defaults;
        }
        SCRIPT_Free(shared);
        return campaign;
    }
    if (shared >= 0 && SW_VisitConfig(shared, true, [](auto, auto, auto) { return false; }))
    {
        SCRIPT_Free(shared);
        shared = -1;
    }
    if (shared < 0)
    {
        struct Bstat info;
        if (Bstat(SW_UserConfigPath.c_str(), &info) == 0 || errno != ENOENT)
        {
            OSD_Printf("Could not read shared Shadow Warrior settings. Using campaign settings.\n");
            SW_UserConfigPath.clear();
            return campaign;
        }
        // Seed missing shared settings from Original when this tree has an Original profile.
        std::string const selected(profile);
        auto const addons = selected.rfind("/addons/");
        if (addons != std::string::npos)
        {
            auto const addon = selected.substr(addons + sizeof("/addons/") - 1);
            if (addon == "wanton" || addon == "dragon")
                shared = SW_LoadUserConfigFile((selected.substr(0, addons) + "/voidsw.cfg").c_str());
        }
    }

    if (shared >= 0)
    {
        if (campaign < 0) campaign = SCRIPT_Init("active campaign settings");
        if (campaign >= 0)
        {
            SW_CopyConfig(campaign, shared, true);
            SW_HasSharedFrameLimit = SW_ParseSharedFrameLimit(
                SCRIPT_GetRaw(shared, "Screen Setup", "MaxFPS"), SW_SharedFrameLimit);
        }
        SCRIPT_Free(shared);
    }
    return campaign;
}

static bool SW_SaveUserConfig(int campaign, char const *filename)
{
    if (SW_UserConfigPath.empty()) return false;
    int const retained = SCRIPT_Init("campaign settings without shared preferences");
    if (retained < 0) return false;
    SW_CopyConfig(retained, campaign, false);
    SW_CopyConfig(retained, SW_LegacyUserConfig, true);

    bool const saved = AndroidWriteFileAtomically(SW_UserConfigPath.c_str(), [campaign](FILE *file) {
        std::string last;
        return SW_VisitConfig(campaign, true, [&](char const *section, char const *entry, char const *value) {
            if (last != section)
            {
                if (fprintf(file, "\n[%s]\n", section) < 0) return false;
                last = section;
            }
            return fprintf(file, "%s = %s\n", entry, value) >= 0;
        });
    });
    if (saved) SCRIPT_Save(retained, filename);
    else OSD_Printf("Could not save shared Shadow Warrior settings. Saving this campaign's settings.\n");
    SCRIPT_Free(retained);
    return saved;
}
