// KPLIB JPEG math by Ken Silverman (1998-2008).
// Android uses the original non-assembly fixed-point transform.
#include "compat.h"
#include "android_kplib_jpeg.h"
static inline int32_t mulshr32(int32_t a,int32_t b) { return (int32_t)((((int64_t)a)*((int64_t)b))>>32); }

void AndroidKpJpegIDCT(int32_t *dc, uint8_t dcflag)
{
#define SQRT2 23726566   //(sqrt(2))<<24
#define C182 31000253    //(cos(PI/8)*2)<<24
#define C18S22 43840978  //(cos(PI/8)*sqrt(2)*2)<<24
#define C38S22 18159528  //(cos(PI*3/8)*sqrt(2)*2)<<24
    int32_t *edc, t0, t1, t2, t3, t4, t5, t6, t7;

    edc = dc+64;
    do
    {
        if (dcflag&1) //pow2char[z])
        {
            t3 = dc[2] + dc[6];
            t2 = (mulshr32(dc[2]-dc[6],SQRT2<<6)<<2) - t3;
            t4 = dc[0] + dc[4]; t5 = dc[0] - dc[4];
            t0 = t4+t3; t3 = t4-t3; t1 = t5+t2; t2 = t5-t2;
            t4 = (mulshr32(dc[5]-dc[3]+dc[1]-dc[7],C182<<6)<<2);
            t7 = dc[1] + dc[7] + dc[5] + dc[3];
            t6 = (mulshr32(dc[3]-dc[5],C18S22<<5)<<3) + t4 - t7;
            t5 = (mulshr32(dc[1]+dc[7]-dc[5]-dc[3],SQRT2<<6)<<2) - t6;
            t4 = (mulshr32(dc[1]-dc[7],C38S22<<6)<<2) - t4 + t5;
            dc[0] = t0+t7; dc[7] = t0-t7; dc[1] = t1+t6; dc[6] = t1-t6;
            dc[2] = t2+t5; dc[5] = t2-t5; dc[4] = t3+t4; dc[3] = t3-t4;
        }
        dc += 8; dcflag >>= 1;
    }
    while (dc < edc);
    dc -= 32; edc -= 24;
    do
    {
        t3 = dc[2*8-32] + dc[6*8-32];
        t2 = (mulshr32(dc[2*8-32]-dc[6*8-32],SQRT2<<6)<<2) - t3;
        t4 = dc[0*8-32] + dc[4*8-32]; t5 = dc[0*8-32] - dc[4*8-32];
        t0 = t4+t3; t3 = t4-t3; t1 = t5+t2; t2 = t5-t2;
        t4 = (mulshr32(dc[5*8-32]-dc[3*8-32]+dc[1*8-32]-dc[7*8-32],C182<<6)<<2);
        t7 = dc[1*8-32] + dc[7*8-32] + dc[5*8-32] + dc[3*8-32];
        t6 = (mulshr32(dc[3*8-32]-dc[5*8-32],C18S22<<5)<<3) + t4 - t7;
        t5 = (mulshr32(dc[1*8-32]+dc[7*8-32]-dc[5*8-32]-dc[3*8-32],SQRT2<<6)<<2) - t6;
        t4 = (mulshr32(dc[1*8-32]-dc[7*8-32],C38S22<<6)<<2) - t4 + t5;
        dc[0*8-32] = t0+t7; dc[7*8-32] = t0-t7; dc[1*8-32] = t1+t6; dc[6*8-32] = t1-t6;
        dc[2*8-32] = t2+t5; dc[5*8-32] = t2-t5; dc[4*8-32] = t3+t4; dc[3*8-32] = t3-t4;
        dc++;
    }
    while (dc < edc);
}

// Original JPEG table and raster math, using client-owned state.
static CONSTEXPR const int32_t pow2long[32] =
{
    0x00000001,0x00000002,0x00000004,0x00000008,
    0x00000010,0x00000020,0x00000040,0x00000080,
    0x00000100,0x00000200,0x00000400,0x00000800,
    0x00001000,0x00002000,0x00004000,0x00008000,
    0x00010000,0x00020000,0x00040000,0x00080000,
    0x00100000,0x00200000,0x00400000,0x00800000,
    0x01000000,0x02000000,0x04000000,0x08000000,
    0x10000000,0x20000000,0x40000000,(int32_t)0x80000000,
};

extern "C" void AndroidKpJpegInitTables(int32_t *unzig, int32_t *zigit, uint8_t *dcflagor,
                                         int32_t *colclip, int32_t *colclipup8, int32_t *colclipup16,
                                         int32_t *crmul, int32_t *cbmul, int32_t (*dct)[64])
{
    int32_t i, j, y;

    int32_t x = 0;  //Back & forth diagonal pattern (aligning bytes for best compression)
    for (i=0; i<16; i+=2)
    {
        for (y=8-1; y>=0; y--)
            if ((unsigned)(i-y) < (unsigned)8) unzig[x++] = (y<<3)+i-y;
        for (y=0; y<8; y++)
            if ((unsigned)(i+1-y) < (unsigned)8) unzig[x++] = (y<<3)+i+1-y;
    }
    for (i=64-1; i>=0; i--) zigit[unzig[i]] = i;
    for (i=64-1; i>=0; i--) dcflagor[i] = (uint8_t)(1<<(unzig[i]>>3));

    for (i=0; i<128; i++) colclip[i] = i+128;
    for (i=128; i<512; i++) colclip[i] = 255;
    for (i=512; i<896; i++) colclip[i] = 0;
    for (i=896; i<1024; i++) colclip[i] = i-896;
    for (i=0; i<1024; i++)
    {
        colclipup8[i] = (colclip[i]<<8);
        colclipup16[i] = (colclip[i]<<16)+0xff000000; //Hack: set alphas to 255
    }
#if B_BIG_ENDIAN == 1
    for (i=0; i<1024; i++)
    {
        colclip[i] = B_SWAP32(colclip[i]);
        colclipup8[i] = B_SWAP32(colclipup8[i]);
        colclipup16[i] = B_SWAP32(colclipup16[i]);
    }
#endif

    for (i=0; i<2048; i++)
    {
        j = i-1024;
        crmul[(i<<1)+0] = j*1470104; //1.402*1048576
        crmul[(i<<1)+1] = j*-748830; //-0.71414*1048576
        cbmul[(i<<1)+0] = j*-360857; //-0.34414*1048576
        cbmul[(i<<1)+1] = j*1858077; //1.772*1048576
    }

    Bmemset((void *)&dct[10][0],0,64*2*sizeof(dct[0][0]));
}

extern "C" int32_t AndroidKpJpegBuildHuffman(const uint8_t *cursor, const uint8_t *lengths,
                                             int32_t *hmax, int32_t *hval, uint8_t *symbols,
                                             int32_t *quickVal, int32_t *quickBits,
                                             int32_t *count, int32_t *quickCount)
{
    int32_t i, j, c, v;
    v = 0; (*count) = 0;
    (*quickCount) = 0;
    for (i=1; i<=16; i++)
    {
        hmax[i] = v+lengths[i];
        hval[i] = (*count)-v;
        Bmemcpy((void *)&symbols[(*count)],(void const *)cursor,(int32_t)lengths[i]);
        if (i <= 10)
            for (c=0; c<lengths[i]; c++)
                for (j=(1<<(10-i)); j>0; j--)
                {
                    quickVal[(*quickCount)] = symbols[(*count)+c];
                    quickBits[(*quickCount)] = i;
                    (*quickCount)++;
                }
        cursor += lengths[i];
        (*count) += lengths[i];
        v = ((v+lengths[i])<<1);
    }
    return *count;
}

extern "C" void AndroidKpJpegHuffmanValue(const int32_t *hmax, const int32_t *hval, const uint8_t *symbols,
                                           int32_t curbits, int32_t num, int32_t *daval, int32_t *dabits)
{
    int32_t b, v, pow2;

    pow2 = pow2long[curbits-1];
    if (num&pow2) v = 1; else v = 0;
    for (b=1; b<=16; b++)
    {
        if (v < hmax[b])
        {
            *dabits = b;
            *daval = symbols[hval[b]+v];
            return;
        }
        pow2 >>= 1; v <<= 1;
        if (num&pow2) v++;
    }
    *dabits = 16; *daval = 0;
}

static inline int32_t mulshr24(int32_t a, int32_t b)
{
    return (int32_t)((((int64_t)a)*((int64_t)b))>>24);
}

extern "C" void AndroidKpJpegPrepareQuant(const uint8_t *kfileptr, int32_t prec, const int32_t *unzig,
                                          const int32_t *cosqr16, int32_t *quant)
{
    int32_t z, v;
    for (z=0; z<64; z++)
    {
        v = (int32_t)(*kfileptr++);
        if (prec) v = (v<<8)+((int32_t)(*kfileptr++));
        v <<= 19;
        if (unzig[z]&7) v = mulshr24(v,cosqr16[unzig[z]&7 ]);
        if (unzig[z]>>3) v = mulshr24(v,cosqr16[unzig[z]>>3]);
        quant[unzig[z]] = v;
    }
}

extern "C" void AndroidKpJpegRenderBlock(const AndroidKpJpegRaster *context, int32_t x, int32_t y, int32_t *ldct)
{
    const AndroidKpJpegRaster &state=*context;
    int32_t i, j, ox, oy, xx, yy, xxx, yyy, xxxend, yyyend, yv, cr = 0, cb = 0, *odc, *dc, *dc2;
    intptr_t p, pp;

    odc = ldct; dc2 = &ldct[10<<6];
    for (yy=0; yy<(state.vsamp<<3); yy+=8)
    {
        oy = y+yy; if ((unsigned)oy >= (unsigned)state.clipydim) { odc += (state.hsamp<<6); continue; }
        pp = oy*state.kp_bytesperline + ((x)<<2) + state.kp_frameplace;
        for (xx=0; xx<(state.hsamp<<3); xx+=8,odc+=64)
        {
            ox = x+xx; if ((unsigned)ox >= (unsigned)state.clipxdim) continue;
            p = pp+(xx<<2);
            dc = odc;
            if (state.lnumcomponents > 1) dc2 = &ldct[(state.lcomphvsamp0<<6)+((yy>>state.lcompvsampshift0)<<3)+(xx>>state.lcomphsampshift0)];
            xxxend = min(state.clipxdim-ox,8);
            yyyend = min(state.clipydim-oy,8);
            if ((state.hsamp == 1) && (xxxend == 8))
            {
                for (yyy=0; yyy<yyyend; yyy++)
                {
                    for (xxx=0; xxx<8; xxx++)
                    {
                        yv = dc[xxx];
                        cr = (dc2[xxx+64]>>(20-1))&~1;
                        cb = (dc2[xxx   ]>>(20-1))&~1;
                        ((int32_t *)p)[xxx] = state.colclipup16[(unsigned)(yv+state.crmul[cr+2048])>>22]+
                                              state.colclipup8[(unsigned)(yv+state.crmul[cr+2049]+state.cbmul[cb+2048])>>22]+
                                              state.colclip[(unsigned)(yv+state.cbmul[cb+2049])>>22];
                    }
                    p += state.kp_bytesperline;
                    dc += 8;
                    if (!((yyy+1)&(state.vsamp-1))) dc2 += 8;
                }
            }
            else if ((state.hsamp == 2) && (xxxend == 8))
            {
                for (yyy=0; yyy<yyyend; yyy++)
                {
                    for (xxx=0; xxx<8; xxx+=2)
                    {
                        yv = dc[xxx];
                        cr = (dc2[(xxx>>1)+64]>>(20-1))&~1;
                        cb = (dc2[(xxx>>1)]>>(20-1))&~1;
                        i = state.crmul[cr+2049]+state.cbmul[cb+2048];
                        cr = state.crmul[cr+2048];
                        cb = state.cbmul[cb+2049];
                        ((int32_t *)p)[xxx] = state.colclipup16[(unsigned)(yv+cr)>>22]+
                                              state.colclipup8[(unsigned)(yv+ i)>>22]+
                                              state.colclip[(unsigned)(yv+cb)>>22];
                        yv = dc[xxx+1];
                        ((int32_t *)p)[xxx+1] = state.colclipup16[(unsigned)(yv+cr)>>22]+
                                                state.colclipup8[(unsigned)(yv+ i)>>22]+
                                                state.colclip[(unsigned)(yv+cb)>>22];
                    }
                    p += state.kp_bytesperline;
                    dc += 8;
                    if (!((yyy+1)&(state.vsamp-1))) dc2 += 8;
                }
            }
            else
            {
                for (yyy=0; yyy<yyyend; yyy++)
                {
                    i = 0; j = 1;
                    for (xxx=0; xxx<xxxend; xxx++)
                    {
                        yv = dc[xxx];
                        j--;
                        if (!j)
                        {
                            j = state.hsamp;
                            cr = (dc2[i+64]>>(20-1))&~1;
                            cb = (dc2[i   ]>>(20-1))&~1;
                            i++;
                        }
                        ((int32_t *)p)[xxx] = state.colclipup16[(unsigned)(yv+state.crmul[cr+2048])>>22]+
                                              state.colclipup8[(unsigned)(yv+state.crmul[cr+2049]+state.cbmul[cb+2048])>>22]+
                                              state.colclip[(unsigned)(yv+state.cbmul[cb+2049])>>22];
                    }
                    p += state.kp_bytesperline;
                    dc += 8;
                    if (!((yyy+1)&(state.vsamp-1))) dc2 += 8;
                }
            }
        }
    }
}
