#pragma once
#include <cache1d.h>
#include <cstddef>
#include <cstdint>

// Read-only planning over the existing native index ABI. The client keeps
// its locks, owners, mutation, allocation and fatal/error paths.
struct AndroidCachePlanResult { int32_t value, offset, index; };
static_assert(sizeof(cacheindex_t)==2*sizeof(void *)+8 &&
    offsetof(cacheindex_t,lock)==0 && offsetof(cacheindex_t,hand)==sizeof(void *) &&
    offsetof(cacheindex_t,leng)==2*sizeof(void *) && offsetof(cacheindex_t,ovh)==2*sizeof(void *)+4);
static_assert(unsigned(CACHE1D_LOCKED)==200);

// Returns false without touching the index or result when the historical
// signed arithmetic cannot be proved bounded. Caller retains original scan.
extern "C" bool AndroidCachePlan(const cacheindex_t *blocks,int32_t count,
    int32_t total,int32_t request,const int32_t *lockrecip,AndroidCachePlanResult *result);
