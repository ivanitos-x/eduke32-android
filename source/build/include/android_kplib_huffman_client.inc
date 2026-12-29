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

static void buildDeflateTables(int32_t btype)
{
    const AndroidKpDeflateTables tables{clen, cclen, ibuf0, nbuf0, ibuf1, nbuf1,
        qhufval0, qhufval1, qhufbit0, qhufbit1, LOGQHUFSIZ0, LOGQHUFSIZ1, ccind};
    AndroidKpDeflateBuildTables(btype, &tables, getbits);
}
