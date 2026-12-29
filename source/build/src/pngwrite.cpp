#include "compat.h"
#include "pngwrite.h"
#include "crc32.h"

#include "vfs.h"

pngwrite_t png;

#include "android_png_writer.h"
#ifndef EDUKE_SHARED_PNG_WRITER
#include "png_writer_kernel.inc"
#endif

static void *pngAlloc(size_t n) { return Xmalloc(n); }
static void *pngZeroAlloc(size_t n, size_t size) { return Xcalloc(n, size); }
static void *pngResize(void *p, size_t n) { return Xrealloc(p, n); }
static void pngRelease(void *p) { Xfree(p); }
static void pngIOWrite(buildvfs_FILE fp, void const *data, size_t n) { (void)buildvfs_fwrite(data, n, 1, fp); }
static mz_ulong pngBound(mz_ulong n) { return compressBound(n); }
static int pngEncode(unsigned char *p, mz_ulong *n, unsigned char const *src, mz_ulong size) { return compress(p, n, src, size); }
static uint32_t pngCrc(void const *p, int n, uint32_t crc) { return Bcrc32(p, n, crc); }
static void pngCheckKeyword(unsigned keylen) { Bassert(keylen < 79); }
static const AndroidPngWriterOps pngOps{pngAlloc, pngZeroAlloc, pngResize, pngRelease, pngIOWrite, pngBound, pngEncode, pngCrc, pngCheckKeyword};

void png_set_pal(uint8_t const *data, int count)
{
#ifdef EDUKE_SHARED_PNG_WRITER
    AndroidPngWriter_SetPal(&png, &pngOps, data, count);
#else
    pngSetPalKernel(png, pngOps, data, count);
#endif
}
void png_set_text(char const *key, char const *text)
{
#ifdef EDUKE_SHARED_PNG_WRITER
    AndroidPngWriter_SetText(&png, &pngOps, key, text);
#else
    pngSetTextKernel(png, pngOps, key, text);
#endif
}
void png_write(buildvfs_FILE file, int width, int height, uint8_t type, uint8_t const *data)
{
#ifdef EDUKE_SHARED_PNG_WRITER
    AndroidPngWriter_Write(&png, &pngOps, file, width, height, type, data);
#else
    pngWriteKernel(png, pngOps, file, width, height, type, data);
#endif
}
