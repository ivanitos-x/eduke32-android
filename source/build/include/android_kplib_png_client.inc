// Independent PNG scanline state view for this KPLIB owner; no core globals.
#include "android_kplib_png.h"
static int32_t filter1st, filterest;
static const AndroidKpPngState pngState{
    kp_frameplace, kp_bytesperline, kp_xres, kp_yres, xsiz, ysiz,
    intlac, ixoff, iyoff, ixstp, iystp, ixsiz, nbpl, xsizbpl,
    kcoltype, bitdepth, olinbuf, opixbuf0, opixbuf1,
    xplc, yplc, xm, filt, xr0, xr1, nfplace, xmn,
    filter1st, filterest, trnsrgb, palcol, abstab10
};
static int32_t initpass() { return AndroidKpPngInitPass(&pngState); }
static void putbuf(const uint8_t *buf, int32_t length) { AndroidKpPngPutBuffer(&pngState, buf, length); }
static void initpngtables() { AndroidKpPngInitTables(hxbit, abstab10); }
