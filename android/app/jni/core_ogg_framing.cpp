#define OV_EXCLUDE_STATIC_CALLBACKS
#include "minivorbis.h"
#include "android_ogg_crc.h"
#include "ogg_framing_api.h"
#include <limits.h>
#include <string.h>

#undef _ogg_malloc
#undef _ogg_realloc
#undef _ogg_free
#define _ogg_malloc(size) allocator->allocate(size)
#define _ogg_realloc(memory,size) allocator->resize(memory,size)
#define _ogg_free(memory) allocator->release(memory)

#define EDUKE_SHARED_OGG_CRC
#define OGG_FRAME_PAGE(name) coreOggPage_##name
#define OGG_FRAME_PAGE_SCOPE static inline
#include "ogg_framing_page.inc"

#define OGG_FRAME_FUNCTION(name) AndroidOgg_##name
#define OGG_FRAME_ALLOC_PARAM ,const AndroidOggFramingAllocator *allocator
#define OGG_FRAME_ALLOC_ARG ,allocator
#include "ogg_framing.inc"
