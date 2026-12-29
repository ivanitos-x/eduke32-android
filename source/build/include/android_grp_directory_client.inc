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
