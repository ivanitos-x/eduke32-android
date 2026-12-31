#pragma once
#include <stdint.h>
struct _BUILDVFS_FIND_REC;
// Pure insertion plan: outputs point into the caller's existing list, never own it.
// Returns 1 for a duplicate with equal/lower priority, 0 for insertion/replacement.
extern "C" int32_t AndroidVfsPlanListEntry(_BUILDVFS_FIND_REC *head, const char *name, int32_t type, int32_t source,
    int16_t const *editStatus, _BUILDVFS_FIND_REC **attach, _BUILDVFS_FIND_REC **replace);
