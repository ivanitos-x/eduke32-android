#include "ogg_framing_api.h"

static void *oggFramingAllocate(size_t size) { return _ogg_malloc(size); }
static void *oggFramingResize(void *memory,size_t size) { return _ogg_realloc(memory,size); }
static void oggFramingRelease(void *memory) { _ogg_free(memory); }

static const AndroidOggFramingAllocator oggFramingAllocator{
    oggFramingAllocate, oggFramingResize, oggFramingRelease
};

#define OGG_FRAME_UNPACK(...) __VA_ARGS__
#define OGG_FRAME_API(result,name,args,call) \
    result ogg_##name args { return AndroidOgg_##name call; }
#define OGG_FRAME_API_ALLOC(result,name,args,call) \
    result ogg_##name args { return AndroidOgg_##name(OGG_FRAME_UNPACK call,&oggFramingAllocator); }
#include "ogg_framing_api.inc"
#undef OGG_FRAME_API_ALLOC
#undef OGG_FRAME_API
#undef OGG_FRAME_UNPACK
