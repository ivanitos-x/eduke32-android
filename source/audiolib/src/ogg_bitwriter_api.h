#pragma once

#include "ogg_allocator.h"

// oggpack_buffer is declared by minivorbis.h.
extern "C" {
#define OGG_WRITE_UNPACK(...) __VA_ARGS__
#define OGG_WRITE_API_ALLOC(result,name,args,call) \
    result AndroidOgg_##name(OGG_WRITE_UNPACK args,const AndroidOggAllocator *);
#include "ogg_bitwriter_api.inc"
#undef OGG_WRITE_API_ALLOC
#undef OGG_WRITE_UNPACK
}
