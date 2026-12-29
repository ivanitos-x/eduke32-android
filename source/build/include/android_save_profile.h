#pragma once

#include <cstdio>
#include <cstdlib>

inline bool AndroidScopedSaveProfileActive()
{
    return std::getenv("EDUKE32_SAF_READ_TREE") != nullptr;
}

inline bool AndroidSaveProfileFile(char *path, size_t capacity, const char *profile, const char *name)
{
    if (!profile || profile[0] != '/') return false;
    int const length = std::snprintf(path, capacity, "%s/%s", profile, name);
    return length >= 0 && size_t(length) < capacity;
}
