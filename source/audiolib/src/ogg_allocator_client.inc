#include "ogg_allocator.h"

static void *oggClientAllocate(size_t size) { return _ogg_malloc(size); }
static void *oggClientResize(void *memory,size_t size) { return _ogg_realloc(memory,size); }
static void oggClientRelease(void *memory) { _ogg_free(memory); }

static const AndroidOggAllocator oggClientAllocator{
    oggClientAllocate, oggClientResize, oggClientRelease
};
