#if defined(EDUKE_SHARED_GRP_DIRECTORY)
#include "android_grp_directory.h"
#else
#include "android_grp_directory_kernel.inc"
#endif

// The existing length routine narrows a filesystem size to int32_t. Retain
// the full width for the GRP bounds check; nested GRP handles must instead
// use their own logical length from kfilelength_internal.
int32_t kfilelength_internal(int32_t handle, const uint8_t *arraygrp, intptr_t *arrayhan, int32_t *arraypos);

static int loadGrpDirectory(const char *filename, const void *header, int32_t headerBytes)
{
    int const group = numgroupfiles;
    int64_t const length = groupfilgrp[group] == GRP_FILESYSTEM
        ? buildvfs_length(groupfil[group])
        : kfilelength_internal(group, groupfilgrp, groupfil, groupfilpos);
#if defined(EDUKE_SHARED_GRP_DIRECTORY)
    int32_t const count = AndroidGrpDirectoryCount(header, headerBytes, length);
#else
    int32_t const count = grpDirectoryCount(header, headerBytes, length);
#endif
    if (count < 0) { kclose_grp(group); return -1; }
    int32_t const bytes = count * 16;
    // An empty GRP is valid; do not depend on malloc(0) semantics.
    auto entries = static_cast<char *>(Xmalloc(bytes ? bytes : 1));
    auto offsets = static_cast<int32_t *>(Xmalloc((count + 1) * sizeof(int32_t)));
    if ((bytes && kread_grp(group, entries, bytes) != bytes) ||
#if defined(EDUKE_SHARED_GRP_DIRECTORY)
        AndroidGrpDirectoryOffsets(entries, bytes, count, length, offsets) < 0)
#else
        grpDirectoryOffsets(entries, bytes, count, length, offsets) < 0)
#endif
    {
        Xfree(entries);
        Xfree(offsets);
        kclose_grp(group);
        return -1;
    }
    // Publish only after the complete directory read and validation succeed.
    gnumfiles[group] = count;
    gfilelist[group] = entries;
    gfileoffs[group] = offsets;
    groupname[group] = Xstrdup(filename);
    return numgroupfiles++;
}

// SSI v1/v2 stores a fixed-size metadata header and 121-byte records.
static int loadSsiDirectory(const char *filename)
{
    int const group = numgroupfiles;
    int64_t const length = groupfilgrp[group] == GRP_FILESYSTEM
        ? buildvfs_length(groupfil[group])
        : kfilelength_internal(group, groupfilgrp, groupfil, groupfilpos);
    uint8_t header[267];
    auto fail = [&]() { kclose_grp(group); return -1; };
    if (length < 8 || kread_grp(group, header, 8) != 8)
        return fail();
    auto le32 = [](const uint8_t *p) -> uint32_t {
        return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
    };
    uint32_t const version = le32(header), count = le32(header+4);
    if (version != 1 && version != 2) return fail();
    int const headerBytes = version == 2 ? 267 : 254;
    int64_t pos = headerBytes + int64_t(count)*121;
    if (pos > length || pos > INT32_MAX ||
        kread_grp(group, header+8, headerBytes-8) != headerBytes-8)
        return fail();
    int cursor = 8;
    auto field = [&](int width, int maxChars) {
        int const chars = header[cursor++];
        if (chars > maxChars) return false;
        for (int i=chars; i<width; ++i)
            if (header[cursor+i] != 0) return false;
        cursor += width;
        return true;
    };
    if (!field(32,31) || (version==2 && !field(12,11)) ||
        !field(70,70) || !field(70,70) || !field(70,70))
        return fail();
    auto entries = static_cast<char *>(Xmalloc(count ? count*16 : 1));
    auto offsets = static_cast<int32_t *>(Xmalloc((count+1)*sizeof(int32_t)));
    uint8_t item[121];
    for (uint32_t i=0; i<count; ++i)
    {
        if (kread_grp(group, item, sizeof(item)) != sizeof(item))
        {
            Xfree(entries); Xfree(offsets); return fail();
        }
        uint32_t const size = le32(item+13);
        if (pos + size > length || pos + size > INT32_MAX)
        {
            Xfree(entries); Xfree(offsets); return fail();
        }
        int const chars = item[0] > 12 ? 12 : item[0];
        Bmemcpy(entries+i*16,item+1,chars);
        entries[i*16+chars]=0;
        offsets[i]=int32_t(pos);
        pos += size;
    }
    offsets[count]=int32_t(pos);
    gnumfiles[group]=count;
    gfilelist[group]=entries;
    gfileoffs[group]=offsets;
    groupname[group]=Xstrdup(filename);
    return numgroupfiles++;
}
