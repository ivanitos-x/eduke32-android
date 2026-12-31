#pragma once

#ifdef __ANDROID__
#include "vfs.h"
#include "android_runtime_options.h"
#include "android_music_candidates.h"
#include <cstdlib>
#include <android/log.h>

// Per playback adapter, on the game thread. Explicit soundtrack files do
// not count as substitutions, even if a mod names an MP3 directly.
static bool androidPlayingMusicReplacement;

// Use the game's VFS so loose tracks and files inside mounted mods follow the
// same search rules as the original soundtrack.
template <typename Play>
bool AndroidTryMusicMP3(char const *name, Play play)
{
    // Explicit session music is an exact VFS request. Consume the request
    // even on failure so the caller cannot substitute a different track.
    if (auto const track = std::getenv("EDUKE_SESSION_TRACK"))
    {
        auto const ext = Bstrrchr(track, '.');
        if (ext && !Bstrcasecmp(ext, ".mp3") && !AndroidMusicMp3Enabled())
            return true;
        auto const file = kopen4loadfrommod(track, 0);
        if (file == buildvfs_kfd_invalid || !play(track, file))
            __android_log_print(ANDROID_LOG_ERROR, "EDuke32", "Requested session track failed to open or decode");
        androidPlayingMusicReplacement = false;
        return true;
    }
    if (!AndroidMusicMp3Enabled() || !name || !*name)
        return false;

    auto tryPath = [&play](std::string const &candidate)
    {
        auto const file = kopen4loadfrommod(candidate.c_str(), 0);
        if (file == buildvfs_kfd_invalid || !play(candidate.c_str(), file))
            return false;
        androidPlayingMusicReplacement = true;
        return true;
    };

    return AndroidTryMusicCandidates(name, ".mp3", tryPath);
}
#endif
