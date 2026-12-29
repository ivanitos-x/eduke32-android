// The two DEFLATE callers (PNG and ZIP) retain their own codebook arrays.
#include "android_kplib_png.h"
static void hufgencode(const int32_t *inbuf, int32_t inum, int32_t *hitab, int32_t *hbmax)
{
    AndroidKpHuffman(inbuf, inum, hitab, hbmax);
}
static void qhufgencode(const int32_t *hitab, const int32_t *hbmax, int32_t *qhval, uint8_t *qhbit, int32_t numbits)
{
    AndroidKpQuickHuffman(hitab, hbmax, qhval, qhbit, numbits);
}
