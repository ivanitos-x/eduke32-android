// Bounded legacy ZIP (non-ZIP64) central directory scan. Reader supplies
// exact reads at absolute offsets; callers retain their own VFS and hash.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace AndroidKplibZipDirectory {
static inline uint16_t u16(const unsigned char *p)
{
    return uint16_t(p[0] | (uint16_t(p[1]) << 8));
}
static inline uint32_t u32(const unsigned char *p)
{
    return uint32_t(u16(p)) | (uint32_t(u16(p+2)) << 16);
}

// NameCapacity includes NUL. Oversize entries are skipped, not truncated
// into aliases. The legacy enumeration client independently bounds its output.
template<size_t NameCapacity, class Read, class Emit>
bool scan(uint64_t length, Read read, Emit emit)
{
    static_assert(NameCapacity > 1 && NameCapacity <= 65536, "legacy ZIP name capacity");
    constexpr uint32_t local = 0x04034b50, central = 0x02014b50, end = 0x06054b50;
    unsigned char header[46];
    char name[NameCapacity];
    if (length < 22 || length > 0x7fffffffu) return false;
    uint64_t pos = 0, limit = length;
    uint32_t entries = 0;
    if (!read(length-22, header, 22)) return false;
    if (u32(header) == end)
    {
        entries = u16(header+10);
        pos = u32(header+16);
        uint64_t const dirSize = u32(header+12), endPos = length-22;
        if (pos > endPos || dirSize > endPos-pos) return false;
        limit = pos+dirSize;
    }
    else
    {
        // Original slow scan for comments/junk after EOCD. Local sizes must
        // be present (data descriptor ZIP recovery is not added).
        for (;;)
        {
            if (pos > length || length-pos < 4 || !read(pos,header,4)) return false;
            uint32_t const signature = u32(header);
            if (signature == central) break;
            if (signature != local || length-pos < 30 || !read(pos,header,30)) return false;
            uint64_t const localSize = uint64_t(30)+u32(header+18)+u16(header+26)+u16(header+28);
            if (localSize > length-pos || entries == 65535) return false;
            pos += localSize;
            ++entries;
        }
    }
    if (pos > limit || uint64_t(entries)*46 > limit-pos) return false;
    for (uint32_t i=0; i<entries; ++i)
    {
        if (pos > limit || limit-pos < sizeof(header) ||
            !read(pos,header,sizeof(header)) || u32(header) != central) return false;
        uint32_t const nameLength = u16(header+28);
        uint64_t const entrySize = uint64_t(46)+nameLength+u16(header+30)+u16(header+32);
        uint32_t const localOffset = u32(header+42);
        if (entrySize > limit-pos || localOffset > length || length-localOffset < 30) return false;
        if (nameLength && nameLength < NameCapacity)
        {
            if (!read(pos+46,name,nameLength)) return false;
            // NUL is invalid inside a ZIP pathname; do not alias another file.
            if (!std::memchr(name,0,nameLength))
            {
                name[nameLength] = 0;
                if (!emit(name,localOffset)) return false;
            }
        }
        pos += entrySize;
    }
    return true;
}
}
