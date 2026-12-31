#include "android_music_candidates.h"

#include <cassert>
#include <cstddef>
#include <string>
#include <vector>

static unsigned char lower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

// Frozen pre-extraction MP3 behavior from android_music.h, including
// rejection and duplicate same-path attempts in music/ itself.
template <typename Try>
bool Legacy(char const *name, Try callback)
{
    if (!name || !*name)
        return false;
    std::string path(name);
    auto const slash = path.find_last_of("/\\");
    auto const base = slash == std::string::npos ? 0 : slash+1;
    auto const dot = path.find_last_of('.');
    if (base == path.size()) return false;
    if (dot != std::string::npos && dot >= base)
    {
        bool mp3 = path.size() - dot == 4;
        if (mp3)
            for (size_t j = 0; j < 4; ++j)
                mp3 &= lower(path[dot+j]) == ".mp3"[j];
        if (dot == base || mp3) return false;
        path.resize(dot);
    }
    path += ".mp3";
    auto const filename = path.substr(base);
    return callback(path) || (base != 0 && callback(filename)) || callback("music/"+filename);
}

int main()
{
    int count = 0;
    for (auto dir : {"", "music/", "dir/", "dir.with.dot/", "dir\\", "a/b/", "/", "\\", "./", "../", "MUSIC/"})
        for (auto stem : {"", ".", "..", "a", ".hidden", "song_name", "sp ace", "x.y", "f..", "тест"})
            for (auto ext : {"", ".", ".mid", ".ogg", ".MP3", ".mp3", ".mP3", ".mp3x", ".FlAc"})
                for (int success = 0; success <= 3; ++success)
                {
                    auto name = std::string(dir) + stem + ext;
                    std::vector<std::string> oldList, newList;
                    auto record = [success](std::vector<std::string>& v, std::string const &s)
                    {
                        v.push_back(s);
                        return int(v.size()) == success;
                    };
                    bool old = Legacy(name.c_str(), [&](auto const &s) { return record(oldList,s); });
                    bool now = AndroidTryMusicCandidates(name.c_str(),".mp3",[&](auto const &s) { return record(newList,s); });
                    assert(old == now && oldList == newList);
                    ++count;
                }

    auto never = [](auto const &) { assert(false); return false; };
    assert(!AndroidTryMusicCandidates(nullptr,".mp3",never));
    assert(!AndroidTryMusicCandidates("test",nullptr,never));
    assert(!AndroidTryMusicCandidates("test","",never));
    assert(!AndroidTryMusicCandidates("test","mp3",never));
    assert(!AndroidTryMusicCandidates("test",".",never));
    assert(!AndroidTryMusicCandidates("abc.OGG",".ogg",never));
    std::vector<std::string> list;
    auto record = [&](auto const &s) { list.push_back(s); return false; };
    AndroidTryMusicCandidates("music/a.mid",".ogg",record);
    assert((list == std::vector<std::string>{"music/a.ogg","a.ogg","music/a.ogg"}));
    assert(count == 3960);
}
