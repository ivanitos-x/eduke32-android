#pragma once
#include <stddef.h>
#include <stdint.h>
// ids refer to elements of the caller-owned complete light array.
// Only the priority byte is read; all other engine state remains untouched.
extern "C" void AndroidSortLightIds(int16_t *ids, size_t count, const void *storage,
                                     size_t stride, size_t priorityOffset);
