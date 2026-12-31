#include <cstring>
#include "android_grp_directory.h"
#include "android_grp_directory_kernel.inc"
extern "C" int32_t AndroidGrpDirectoryCount(const void *header, int32_t headerBytes, int64_t archiveBytes)
{
    return grpDirectoryCount(header, headerBytes, archiveBytes);
}
extern "C" int32_t AndroidGrpDirectoryOffsets(void *directory, int32_t directoryBytes, int32_t count,
                                               int64_t archiveBytes, int32_t *offsets)
{
    return grpDirectoryOffsets(directory, directoryBytes, count, archiveBytes, offsets);
}

#include "vfs.h"
#include "android_vfs_list_plan.h"
#include "android_vfs_list_plan_kernel.inc"

extern "C" int32_t AndroidVfsPlanListEntry(BUILDVFS_FIND_REC *head, const char *name, int32_t type, int32_t source,
    int16_t const *editStatus, BUILDVFS_FIND_REC **attach, BUILDVFS_FIND_REC **replace)
{
    return vfsPlanListEntry(head, name, type, source, editStatus, attach, replace);
}
