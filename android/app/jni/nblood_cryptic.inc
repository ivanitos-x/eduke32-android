// Included after levelLoadMapInfo. Keep BloodINI and the base episode indices intact.
#include "polymost.h"
static int crypticEpisode = -1;
static bool crypticActive;
static const char *const extraArt[] = {"CPART07.AR_", "CPART15.AR_"};
static const char *const baseArt[] = {"TILES007.ART", "TILES015.ART"};

static bool episodeFile(const char *name, const char *magic = nullptr)
{
    int f = kopen4loadfrommod(name, 0);
    if (f < 0) return false;
    char tag[4];
    bool ok = kfilelength(f) > 16 && (!magic || (kread(f, tag, 4) == 4 && !memcmp(tag, magic, 4)));
    kclose(f);
    return ok;
}

static bool matchingArt(int index)
{
    uint32_t headers[2][4] = {};
    for (int i = 0; i < 2; ++i)
    {
        int f = kopen4loadfrommod(i ? extraArt[index] : baseArt[index], 0);
        if (f < 0) return false;
        auto h = headers[i];
        bool ok = kread(f, h, 16) == 16 && h[0] == 1 && h[2] <= h[3] && h[3] < MAXTILES;
        uint32_t count = h[3]-h[2]+1;
        if (ok && count <= 1024)
        {
            uint16_t sizes[2048];
            ok = kread(f, sizes, 4*count) == int(4*count);
            int64_t bytes = 16 + 8*count;
            for (unsigned j=0; ok && j<count; ++j)
                bytes += int64_t(sizes[j])*sizes[j+count];
            ok = ok && bytes <= kfilelength(f);
        }
        else ok = false;
        kclose(f);
        if (!ok) return false;
    }
    return headers[0][2] == headers[1][2] && headers[0][3] == headers[1][3];
}

static void appendCryptic()
{
    crypticEpisode = -1;
    if (!pINISelected || Bstrcasecmp(pINISelected->zName, "BLOOD.INI") ||
        gEpisodeCount < 1 || gEpisodeCount >= kMaxEpisodes-1 ||
        !episodeFile("CRYPTIC.INI") || !matchingArt(0) || !matchingArt(1)) return;
    IniFile ini("CRYPTIC.INI");
    const char *section = "Episode1";
    if (!ini.SectionExists(section) || ini.GetKeyInt(section,"BloodBathOnly",0)) return;
    auto &ep = gEpisodeInfo[gEpisodeCount];
    ep = {};
    strcpy(ep.title,"Cryptic Passage");
    ep.cutsceneAWavRsrcID = ep.cutsceneBWavRsrcID = -1;
    for (int j=0; j<kMaxLevels; ++j)
    {
        char key[16], path[BMAX_PATH];
        snprintf(key,sizeof(key),"Map%d",j+1);
        const char *map = ini.GetKeyString(section,key,nullptr);
        if (!map) break;
        if (!*map || strpbrk(map,"/\\:." ) || strlen(map)+5 > sizeof(path) || !ini.SectionExists(map)) return;
        snprintf(path,sizeof(path),"%s.MAP",map);
        if (!episodeFile(path,"BLM\x1a")) return;
        auto &level = ep.levelsInfo[j];
        strcpy(level.Filename,map);
        levelLoadMapInfo(&ini,&level,map);
        ++ep.nLevels;
    }
    if (!ep.nLevels) return;
    for (int j=0; j<ep.nLevels; ++j)
        if (ep.levelsInfo[j].EndingA > ep.nLevels || ep.levelsInfo[j].EndingB > ep.nLevels) return;
    crypticEpisode = gEpisodeCount++;
}

// The User Map picker and -map feed the same level entry point.
static bool selectCrypticMap(const char *path)
{
    if (crypticEpisode < 0 || !path || gGameOptions.nGameType != kGameTypeSinglePlayer) return false;
    if (path[0] == '.' && path[1] == '/') path += 2;
    if (strpbrk(path, "/\\:")) return false;
    auto const dot = strrchr(path, '.');
    if (dot && Bstrcasecmp(dot, ".map")) return false;
    size_t const length = dot ? size_t(dot - path) : strlen(path);
    auto const &episode = gEpisodeInfo[crypticEpisode];
    for (int level = 0; level < episode.nLevels; ++level)
    {
        auto const name = episode.levelsInfo[level].Filename;
        if (strlen(name) != length || Bstrncasecmp(name, path, length)) continue;
        levelSetupOptions(crypticEpisode, level);
        return true;
    }
    return false;
}

void androidEpisodeArt(const GAMEOPTIONS &opt)
{
    bool cryptic = crypticEpisode >= 0 && opt.nEpisode == crypticEpisode &&
        unsigned(opt.nLevel) < unsigned(gEpisodeInfo[crypticEpisode].nLevels) &&
        !Bstrcasecmp(opt.zLevelName,gEpisodeInfo[crypticEpisode].levelsInfo[opt.nLevel].Filename);
    if (cryptic == crypticActive) return;
    const auto files = cryptic ? extraArt : baseArt;
    if (!LoadArtFile(files[0]) || !LoadArtFile(files[1]))
    {
        LoadArtFile(baseArt[0]);
        LoadArtFile(baseArt[1]);
        cryptic = false;
    }
    crypticActive = cryptic;
    if (videoGetRenderMode() != REND_CLASSIC) gltexinvalidatetype(INVALIDATE_ALL);
    LOG_F(INFO,"Blood Cryptic Passage ART active=%d",int(cryptic));
}
