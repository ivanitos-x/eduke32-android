// KPLIB CPU kernels operate entirely on storage owned by the calling engine.
#pragma once
#include <stdint.h>

extern "C" void AndroidKpHuffman(const int32_t *inbuf, int32_t inum, int32_t *hitab, int32_t *hbmax);
extern "C" void AndroidKpQuickHuffman(const int32_t *hitab, const int32_t *hbmax,
                                      int32_t *qhval, uint8_t *qhbit, int32_t numbits);
extern "C" void AndroidKpPngInitTables(int32_t (*hxbit)[2], int32_t *abstab10);

// Block-table state belongs to the calling decoder. The reader callback
// uses its existing ZIP or PNG bit cursor and preserves refill semantics.
struct AndroidKpDeflateTables
{
    int32_t *clen, *cclen, *ibuf0, *nbuf0, *ibuf1, *nbuf1;
    int32_t *qhufval0, *qhufval1;
    uint8_t *qhufbit0, *qhufbit1;
    int32_t quickBits0, quickBits1;
    const int32_t *ccind;
};
extern "C" void AndroidKpDeflateBuildTables(int32_t btype, const AndroidKpDeflateTables *state,
                                             int32_t (*readBits)(int32_t));

// PNG chunk metadata and initial palette/pitch setup are non-hot paths.
// References point to the original client's variables, including the input
// cursor and current IDAT length. Division and invalid-color handling stay
// client callbacks so neither division tables nor debug semantics are merged.
struct AndroidKpPngMetadataState
{
    const uint8_t *&filptr;
    int32_t &leng, &xsiz, &ysiz, &intlac, &paleng, &bakcol, &bakr, &bakg, &bakb;
    int32_t &trnsrgb, &filter1st, &filterest;
    int8_t &bitdepth, &kcoltype;
    int32_t *palcol;
};
extern "C" int32_t AndroidKpPngReadMetadata(const AndroidKpPngMetadataState *state,
    int32_t (*divide)(int32_t,int32_t), void (*unexpectedTransparency)());
extern "C" int32_t AndroidKpPngPreset(int8_t kcoltype, int8_t bitdepth, int32_t xsiz,
    int32_t *xmn, int32_t *palcol, int32_t *xsizbpl, uintptr_t scanlineCapacity);

// The client supplies references to its existing variables, including the
// exported PNG metadata. A const view cannot rebind pointers/references;
// mutable members below explicitly refer to that client's scanline state.
struct AndroidKpPngState
{
    const intptr_t &kp_frameplace;
    const int32_t &kp_bytesperline, &kp_xres, &kp_yres, &xsiz, &ysiz;
    int32_t &intlac, &ixoff, &iyoff, &ixstp, &iystp, &ixsiz, &nbpl, &xsizbpl;
    const int8_t &kcoltype, &bitdepth;
    uint8_t *olinbuf, *opixbuf0, *opixbuf1;
    int32_t &xplc, &yplc, &xm, &filt, &xr0, &xr1;
    intptr_t &nfplace;
    const int32_t *xmn;
    int32_t &filter1st, &filterest;
    const int32_t &trnsrgb;
    const int32_t *palcol, *abstab10;
};
extern "C" int32_t AndroidKpPngInitPass(const AndroidKpPngState *context);
extern "C" void AndroidKpPngPutBuffer(const AndroidKpPngState *context, const uint8_t *buf, int32_t length);
