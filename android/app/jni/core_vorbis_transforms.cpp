// Pure transforms from minivorbis.h; allocation and lookup initialization stay in clients.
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
#define mdct_forward AndroidVorbis_mdct_forward
#define mdct_backward AndroidVorbis_mdct_backward
#define drft_forward AndroidVorbis_drft_forward
#define drft_backward AndroidVorbis_drft_backward
extern "C" {
#include "vorbis_mdct_kernels.inc"
#include "vorbis_drft_kernels.inc"
}
