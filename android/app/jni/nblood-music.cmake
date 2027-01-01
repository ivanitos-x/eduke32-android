# NBlood uses the shared SF2 driver and its own SOUNDS.RFF lookup.
# Do not ask S_OpenAudio to substitute formats for explicit session music.
set(original [=[    hSong = gSoundRes.Lookup(songName, "MID");
    int32_t fp = hSong ? -1 : S_OpenAudio(songName, 0, 1);]=])
set(replacement [=[    const char *requested = getenv("EDUKE_SESSION_TRACK");
    int32_t fp;
    const char *path = requested ? requested : songName;
    const char *ext = strrchr(path, '.');
    if (ext && !Bstrcasecmp(ext, ".mp3"))
        return AndroidMusicMp3Enabled() ? bloodPlayMp3(path, bLoop) : 2;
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
        if (fp < 0 && bloodTryReplacement(songName, bLoop)) return 0;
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
blood_audio_replace(source_contents "        nSongSize = nNewSongSize;" [=[        nSongSize = nNewSongSize;
        bloodLoopSong = (!requested && bLoop && !bWaveMusic) ? songName : "";]=])
foreach(stop IN ITEMS "sndStopSong(void)" "sndFadeSong(int nTime)")
    blood_audio_replace(source_contents "void ${stop}\n{" "void ${stop}\n{\n    bloodLoopSong.clear();")
endforeach()
string(APPEND source_contents [=[
void AndroidRefreshMusic()
{
    if (!MusicToggle || !pSongPtr || bloodLoopSong.empty() || getenv("EDUKE_SESSION_TRACK"))
        return;
    // Resolution may replace the saved name, so keep a stable copy.
    std::string const song = bloodLoopSong;
    if (!bWaveMusic && AndroidMusicMp3Enabled())
        bloodTryReplacement(song.c_str(), true);
    else if (bWaveMusic && nWaveMusicHandle > 0 && !AndroidMusicMp3Enabled())
        sndPlaySong(song.c_str(), true);
}
]=])

# Keep existing loose non-MIDI formats ahead of derived replacements.
blood_audio_replace(source_contents "    if (!Bmemcmp(pNewSongPtr, \"MThd\", 4))\n    {" [=[    if (!Bmemcmp(pNewSongPtr, "MThd", 4))
    {
        if (!requested && bloodTryReplacement(songName, bLoop))
        {
            ALIGNED_FREE_AND_NULL(pNewSongPtr);
            return 0;
        }]=])
set(source_contents "#include \"${EDUKE_ROOT}/source/build/include/android_music_candidates.h\"\n#include \"${EDUKE_ROOT}/source/build/include/android_runtime_options.h\"\n${source_contents}")
blood_audio_replace(source_contents "int sndPlaySong(const char *songName, bool bLoop)"
    "decltype(FX_Play) MV_PlayMP3;\n#include \"${CMAKE_CURRENT_LIST_DIR}/nblood_music_mp3.inc\"\nint sndPlaySong(const char *songName, bool bLoop)")
