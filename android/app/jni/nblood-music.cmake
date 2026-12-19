# NBlood uses the shared SF2 driver and its own SOUNDS.RFF lookup.
# Do not ask S_OpenAudio to substitute formats for explicit session music.
set(original [=[    hSong = gSoundRes.Lookup(songName, "MID");
    int32_t fp = hSong ? -1 : S_OpenAudio(songName, 0, 1);]=])
set(replacement [=[    const char *requested = getenv("EDUKE_SESSION_TRACK");
    char resourceName[BMAX_PATH];
    int32_t fp;
    if (requested)
    {
        fp = kopen4loadfrommod(requested, 0);
        Bstrncpyz(resourceName, requested, sizeof(resourceName));
        char *dot = strrchr(resourceName, '.');
        if (dot) *dot = 0;
        songName = resourceName;
        hSong = nullptr;
    }
    else
    {
        hSong = gSoundRes.Lookup(songName, "MID");
        fp = hSong ? -1 : S_OpenAudio(songName, 0, 1);
    }]=])
string(FIND "${source_contents}" "${original}" offset)
if(offset EQUAL -1)
    message(FATAL_ERROR "NBlood song resolver changed")
endif()
string(REPLACE "${original}" "${replacement}" source_contents "${source_contents}")
string(APPEND source_contents [=[
void AndroidRefreshMusic() {}
]=])
