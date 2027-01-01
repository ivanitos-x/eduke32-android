// This adapter owns only the input allocation. The mixer releases decoder state.
// Remember only an implicit looping track. Never restart an explicit track,
// one-shot, stopped song or unrelated native waveform on a menu change.
static std::string bloodLoopSong;

static int bloodPlayMp3(const char *path, bool loop)
{
    int const file = kopen4loadfrommod(path, 0);
    if (file < 0) return 2;
    int const size = kfilelength(file);
    if (size < 4) { kclose(file); return 3; }
    char *data = (char *)Xaligned_alloc(16, size);
    bool const complete = data && kread(file, data, size) == size;
    kclose(file);
    if (!complete)
    {
        ALIGNED_FREE_AND_NULL(data);
        return 4;
    }
    int const handle = MV_PlayMP3(data, size, loop ? 0 : -1, 0, 0,
        MusicVolume, MusicVolume, MusicVolume, FX_MUSIC_PRIORITY, fix16_one, (intptr_t)&nWaveMusicHandle);
    if (handle <= FX_Ok)
    {
        ALIGNED_FREE_AND_NULL(data);
        return 5;
    }
    if (bWaveMusic && nWaveMusicHandle >= 0)
        FX_StopSound(nWaveMusicHandle);
    MUSIC_StopSong();
    nWaveMusicHandle = handle;
    bWaveMusic = true;
    ALIGNED_FREE_AND_NULL(pSongPtr);
    pSongPtr = data;
    nSongSize = size;
    bloodLoopSong.clear();
    return 0;
}

static bool bloodTryReplacement(const char *name, bool loop)
{
    bool const played = AndroidMusicMp3Enabled() && AndroidTryMusicCandidates(name, ".mp3",
        [loop](std::string const &path) { return bloodPlayMp3(path.c_str(), loop) == 0; });
    if (played && loop) bloodLoopSong = name;
    return played;
}
