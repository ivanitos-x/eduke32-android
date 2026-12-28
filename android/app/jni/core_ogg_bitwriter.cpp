#define OV_EXCLUDE_STATIC_CALLBACKS
#include "minivorbis.h"
#include "ogg_bitwriter_api.h"
#include <limits.h>
#include <string.h>

#undef _ogg_malloc
#undef _ogg_realloc
#undef _ogg_free
#define _ogg_malloc(size) allocator->allocate(size)
#define _ogg_realloc(memory,size) allocator->resize(memory,size)
#define _ogg_free(memory) allocator->release(memory)

#define OGG_WRITE_FUNCTION(name) AndroidOgg_##name
#define OGG_WRITE_ALLOC_TYPE ,const AndroidOggAllocator *
#define OGG_WRITE_ALLOC_PARAM ,const AndroidOggAllocator *allocator
#define OGG_WRITE_ALLOC_ARG ,allocator
#include "ogg_bitpack_mask.inc"
#include "ogg_bitwriter_clear.inc"
#include "ogg_bitwriter.inc"
