#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

template <typename Write>
bool AndroidWriteFileAtomically(char const *path, Write write)
{
    // The temporary file must be on the same filesystem as the destination.
    std::string temporary = std::string(path) + ".tmp.XXXXXX";
    int const fd = mkstemp(temporary.data());
    if (fd < 0) return false;

    bool complete = false;
    if (auto *file = fdopen(fd, "wb"))
    {
        complete = write(file) && !ferror(file) && fflush(file) == 0 && fsync(fd) == 0;
        if (fclose(file) != 0) complete = false;
    }
    else close(fd);

    if (complete && rename(temporary.c_str(), path) == 0) return true;
    unlink(temporary.c_str());
    return false;
}
