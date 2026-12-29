#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Count from a complete 16-byte GRP header, or -1 for invalid metadata.
int32_t AndroidGrpDirectoryCount(const void *header, int32_t headerBytes, int64_t archiveBytes);
// Validate the complete directory before writing offsets or name terminators.
// archiveBytes is the logical archive length, not the containing file length.
int32_t AndroidGrpDirectoryOffsets(void *directory, int32_t directoryBytes, int32_t count,
                                   int64_t archiveBytes, int32_t *offsets);
#ifdef __cplusplus
}
#endif
