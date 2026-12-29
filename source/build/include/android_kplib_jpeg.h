// Original KPLIB JPEG IDCT by Ken Silverman; caller owns 64 coefficients.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void AndroidKpJpegIDCT(int32_t *coefficients, uint8_t rowFlags);
#ifdef __cplusplus
}
#endif

// JPEG setup/coefficients/raster math uses only caller memory. The parser,
// Huffman bit cursor, MCU state, progressive storage and plugin callback
// stay with the client.
#ifdef __cplusplus
extern "C" {
#endif
void AndroidKpJpegInitTables(int32_t *unzig, int32_t *zigit, uint8_t *dcflagor,
                             int32_t *colclip, int32_t *colclipup8, int32_t *colclipup16,
                             int32_t *crmul, int32_t *cbmul, int32_t (*dct)[64]);
int32_t AndroidKpJpegBuildHuffman(const uint8_t *cursor, const uint8_t *lengths,
                                int32_t *hmax, int32_t *hval, uint8_t *symbols,
                                int32_t *quickVal, int32_t *quickBits,
                                int32_t *count, int32_t *quickCount);
void AndroidKpJpegHuffmanValue(const int32_t *hmax, const int32_t *hval, const uint8_t *symbols,
                              int32_t curbits, int32_t num, int32_t *daval, int32_t *dabits);
void AndroidKpJpegPrepareQuant(const uint8_t *kfileptr, int32_t prec, const int32_t *unzig,
                              const int32_t *cosqr16, int32_t *quant);

typedef struct AndroidKpJpegRaster
{
    intptr_t kp_frameplace;
    int32_t kp_bytesperline, clipxdim, clipydim;
    int32_t hsamp, vsamp, lnumcomponents, lcomphvsamp0, lcompvsampshift0, lcomphsampshift0;
    const int32_t *colclip, *colclipup8, *colclipup16, *crmul, *cbmul;
} AndroidKpJpegRaster;
void AndroidKpJpegRenderBlock(const AndroidKpJpegRaster *context, int32_t x, int32_t y, int32_t *ldct);
#ifdef __cplusplus
}
#endif
