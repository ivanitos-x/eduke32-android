# NBlood uses the shared SF2 driver and its own SOUNDS.RFF lookup.
# Do not ask S_OpenAudio to substitute formats for explicit session music.
set(original [=[    hSong = gSoundRes.Lookup(songName, "MID");
    int32_t fp = hSong ? -1 : S_OpenAudio(songName, 0, 1);]=])
set(replacement [=[    const char *requested = getenv("EDUKE_SESSION_TRACK");
    int32_t fp;
    if (requested)
    {
        fp = kopen4loadfrommod(requested, 0);
        if (EDUKE32_PREDICT_FALSE(fp < 0))
        {
            OSD_Printf(OSD_ERROR "sndPlaySong(): error: can't open requested session track \"%s\" for playback!\n", requested);
            return 2;
        }
        songName = requested;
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
# FX_Play's second argument is the actual byte length, not the loop flag.
# Preserve looping's existing 0/0 range; a one-shot uses loopstart=-1.
set(wave_music_old "FX_Play(pNewSongPtr, bLoop ? nNewSongSize : -1, 0, 0, 0, MusicVolume")
set(wave_music_new "FX_Play(pNewSongPtr, nNewSongSize, bLoop ? 0 : -1, 0, 0, MusicVolume")
string(FIND "${source_contents}" "${wave_music_old}" wave_music_offset)
if(wave_music_offset EQUAL -1)
    message(FATAL_ERROR "Revalidate NBlood waveform music bounds and loop flag")
endif()
string(REPLACE "${wave_music_old}" "${wave_music_new}" source_contents "${source_contents}")
string(APPEND source_contents [=[
void AndroidRefreshMusic() {}
]=])
