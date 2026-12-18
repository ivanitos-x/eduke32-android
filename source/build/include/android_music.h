#pragma once

#ifdef __ANDROID__
#include "vfs.h"
#include "android_runtime_options.h"
#include <string>

// Per playback adapter, on the game thread. Explicit soundtrack files do
// not count as substitutions, even if a mod names an MP3 directly.
static bool androidPlayingMusicReplacement;

// Use the game's VFS so loose tracks and files inside mounted mods follow the
// same search rules as the original soundtrack.
template <typename Play>
bool AndroidTryMusicMP3(char const *name, Play play)
{
    if (!AndroidMusicMp3Enabled() || !name || !*name)
        return false;

    std::string path(name);
    auto const slash = path.find_last_of("/\\");
    auto const base = slash == std::string::npos ? 0 : slash + 1;
    auto const dot = path.find_last_of('.');
    if (base == path.size())
        return false;
    if (dot != std::string::npos && dot >= base)
    {
        if (dot == base || Bstrcasecmp(path.c_str() + dot, ".mp3") == 0)
            return false;
        path.resize(dot);
    }
    path += ".mp3";

    auto tryPath = [&play](std::string const &candidate)
    {
        auto const file = kopen4loadfrommod(candidate.c_str(), 0);
        if (file == buildvfs_kfd_invalid || !play(candidate.c_str(), file))
            return false;
        androidPlayingMusicReplacement = true;
        return true;
    };

    auto const filename = path.substr(base);
    return tryPath(path) || (base != 0 && tryPath(filename)) || tryPath("music/" + filename);
}
#endif
