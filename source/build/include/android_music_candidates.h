#pragma once

#include <string>

// Pure candidate ordering; the caller owns the selected file/source policy and
// any playback handles. Explicit session tracks never pass through this helper.
// Keep existing same-directory, basename and music/ fallback order (including
// repeated names), and stop immediately after a successful caller callback.
template <typename Try>
bool AndroidTryMusicCandidates(char const *name, char const *extension, Try tryPath)
{
    if (!name || !*name || !extension || extension[0] != '.' || !extension[1])
        return false;

    std::string path(name);
    auto const slash = path.find_last_of("/\\");
    auto const base = slash == std::string::npos ? 0 : slash + 1;
    auto const dot = path.find_last_of('.');
    if (base == path.size())
        return false;

    if (dot != std::string::npos && dot >= base)
    {
        auto asciiLower = [](unsigned char c) -> unsigned char { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; };
        auto sameExtension = [&]()
        {
            size_t i = dot;
            size_t j = 0;
            while (i < path.size() && extension[j] &&
                   asciiLower(path[i]) == asciiLower(extension[j]))
            {
                ++i;
                ++j;
            }
            return i == path.size() && extension[j] == '\0';
        };
        if (dot == base || sameExtension())
            return false;
        path.resize(dot);
    }
    path += extension;

    auto const filename = path.substr(base);
    return tryPath(path) || (base != 0 && tryPath(filename)) || tryPath("music/" + filename);
}
