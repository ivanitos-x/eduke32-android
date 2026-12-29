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
