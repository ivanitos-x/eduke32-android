// Transforms and lookup generation from minivorbis.h. Allocation stays in clients.
#include <math.h>
#ifdef _WIN32
# include <malloc.h>
#else
# include <alloca.h>
#endif
#include "vorbis_transform_types.h"
#ifdef MDCT_INTEGERIZED
#error Android shared Vorbis transforms require floating-point MDCT
#endif
#if defined(__GNUC__)
#define STIN static __inline__
#elif defined(_WIN32)
#define STIN static __inline
#else
#define STIN static
#endif

// Match the math constants and Windows rounding used by minivorbis.h.
#ifndef M_PI
#define M_PI (3.1415926536f)
#endif
#if defined(_WIN32) && !defined(__SYMBIAN32__)
#define rint(x) (floor((x)+0.5f))
#endif
#include "vorbis_lookup_kernels.inc"

extern "C" void AndroidVorbis_prepareMdct(mdct_lookup *lookup, int n, DATA_TYPE *trig, int *bitrev)
{
    vorbisPrepareMdct(lookup, n, trig, bitrev);
}

extern "C" void AndroidVorbis_prepareDrft(int n, float *trigcache, int *splitcache)
{
    vorbisPrepareDrft(n, trigcache, splitcache);
}

#define mdct_forward AndroidVorbis_mdct_forward
#define mdct_backward AndroidVorbis_mdct_backward
#define drft_forward AndroidVorbis_drft_forward
#define drft_backward AndroidVorbis_drft_backward
extern "C" {
#include "vorbis_mdct_kernels.inc"
#include "vorbis_drft_kernels.inc"
}
