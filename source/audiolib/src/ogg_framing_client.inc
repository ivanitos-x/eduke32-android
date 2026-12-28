#include "ogg_framing_api.h"

#define OGG_FRAME_UNPACK(...) __VA_ARGS__
#define OGG_FRAME_API(result,name,args,call) \
    result ogg_##name args { return AndroidOgg_##name call; }
#define OGG_FRAME_API_ALLOC(result,name,args,call) \
    result ogg_##name args { return AndroidOgg_##name(OGG_FRAME_UNPACK call,&oggClientAllocator); }
#include "ogg_framing_api.inc"
#undef OGG_FRAME_API_ALLOC
#undef OGG_FRAME_API
#undef OGG_FRAME_UNPACK
