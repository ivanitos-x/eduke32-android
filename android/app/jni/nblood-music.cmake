# The pinned Blood mixer has no MP3 substitution path. Its music resolver
# already tries SOUND.RFF MIDI and native audio. Preserve a running track
# when the shared preference changes (including its loop and SoundFont).
string(APPEND source_contents [=[
void AndroidRefreshMusic() {}
]=])
