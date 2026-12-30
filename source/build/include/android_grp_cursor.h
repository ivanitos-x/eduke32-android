#pragma once
#include <cstdint>
#include <climits>
#include <cstdio>

namespace AndroidGrpCursor {
// Absolute seek positions are signed 32-bit in the existing VFS API.
static inline int32_t seekPosition(int32_t begin, int32_t end, int32_t current,
                                   int32_t offset, int whence)
{
    if (begin < 0 || end < begin) return -1;
    int64_t candidate = offset;
    switch (whence)
    {
    case SEEK_SET: break;
    case SEEK_END: candidate += int64_t(end)-begin; break;
    case SEEK_CUR: candidate += current; break;
    default: return -1;
    }
    return candidate >= 0 && candidate <= INT32_MAX ? int32_t(candidate) : -1;
}

// Returns bounded byte count, zero at/after EOF, or -1 for invalid requests.
// Never form a negative read count or wrap physical offsets of nested members.
static inline int32_t readWindow(int64_t parent, int32_t begin, int32_t end,
                                 int32_t current, int32_t count, int32_t &absolute)
{
    if (parent < 0 || parent > INT32_MAX || begin < 0 || end < begin ||
        current < 0 || count < 0)
        return -1;
    int32_t const length = end-begin;
    if (current >= length || count == 0) return 0;
    int32_t const remaining = length-current;
    if (count > remaining) count = remaining;
    int64_t const start = parent+int64_t(begin)+current;
    if (start > INT32_MAX || start+count > INT32_MAX) return -1;
    absolute = int32_t(start);
    return count;
}
}
