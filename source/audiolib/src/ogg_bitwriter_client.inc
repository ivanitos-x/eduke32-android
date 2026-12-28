#include "ogg_bitwriter_api.h"

#define OGG_WRITE_UNPACK(...) __VA_ARGS__
#define OGG_WRITE_API_ALLOC(result,name,args,call) \
    result name args { return AndroidOgg_##name(OGG_WRITE_UNPACK call,&oggClientAllocator); }
#include "ogg_bitwriter_api.inc"
#undef OGG_WRITE_API_ALLOC
#undef OGG_WRITE_UNPACK
