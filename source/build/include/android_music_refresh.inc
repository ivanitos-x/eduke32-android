// Duke and Rednukem share the map/music slot model. Re-resolve the
// current slot without firing a CON level event or advancing the CD index.
void AndroidRefreshMusic()
{
    if (!ud.config.MusicToggle || !MusicPtr ||
        AndroidMusicMp3Enabled() == androidPlayingMusicReplacement)
        return;
    if (MusicIsWaveform && (MusicVoice < 0 || !FX_SoundActive(MusicVoice)))
        return;

    bool const wasPaused = MusicPaused;
    bool const changed = AndroidReplaceCurrentMusic();
    if (changed && wasPaused)
    {
        MusicPaused = false;
        S_PauseMusic(true);
    }
}
