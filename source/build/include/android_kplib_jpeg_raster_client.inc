// The public kplib_yrbrend_func still points at this client-owned wrapper,
// which preserves custom rendering callbacks and per-engine state.
#include "android_kplib_jpeg.h"
static void yrbrend(int32_t x,int32_t y,int32_t *ldct)
{
    const AndroidKpJpegRaster state{kp_frameplace,kp_bytesperline,clipxdim,clipydim,lcomphsamp[0],lcompvsamp[0],
        lnumcomponents,lcomphvsamp0,lcompvsampshift0,lcomphsampshift0,colclip,colclipup8,colclipup16,crmul,cbmul};
    AndroidKpJpegRenderBlock(&state,x,y,ldct);
}
