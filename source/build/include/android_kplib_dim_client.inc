// Preserve the owner ABI and the optional image format build switches.
#include "android_kplib_simple.h"
void kpgetdim(const char *buf, int32_t leng, int32_t *xsiz, int32_t *ysiz)
{
    AndroidKpGetDim(buf, leng, xsiz, ysiz,
#ifdef KPCEL
                    1,
#else
                    0,
#endif
#ifdef KPDDS
                    1
#else
                    0
#endif
    );
}
