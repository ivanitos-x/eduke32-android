// Private linkage keeps internal TSF calls independent of the client DSOs.
#define TSF_STATIC
#define TSF_EXPLICIT_CONFIG
#define TSF_CONFIGURED_ONLY
#define TSF_IMPLEMENTATION
#include "tsf.h"

#define TSF_FORWARD(result, name, params, args) \
    extern "C" result AndroidTsf_##name params { return tsf_##name args; }
#include "android_tsf_api.inc"
#undef TSF_FORWARD
