#pragma once

// Ogg types are supplied by minivorbis.h. Allocations stay with the client
// that owns the corresponding stream, sync state, or packet.
struct AndroidOggFramingAllocator {
    void *(*allocate)(size_t);
    void *(*resize)(void *,size_t);
    void (*release)(void *);
};

extern "C" {
#define OGG_FRAME_UNPACK(...) __VA_ARGS__
#define OGG_FRAME_API(result,name,args,call) result AndroidOgg_##name args;
#define OGG_FRAME_API_ALLOC(result,name,args,call) \
    result AndroidOgg_##name(OGG_FRAME_UNPACK args,const AndroidOggFramingAllocator *);
#include "ogg_framing_api.inc"
#undef OGG_FRAME_API_ALLOC
#undef OGG_FRAME_API
#undef OGG_FRAME_UNPACK
}
