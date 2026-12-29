// KPLIB simple format decoders by Ken Silverman (1998-2008).
// Original implementation retained; output and metadata belong to the caller.
#include "compat.h"
#include "android_kplib_simple.h"
#if !defined(_WIN32)
static FORCE_INLINE CONSTEXPR int32_t klrotl(int32_t i, int sh) { return (i >> (-sh)) | (i << sh); }
#else
# include <intrin.h>
# define klrotl(i, sh) _lrotl(i, sh)
#endif

int32_t AndroidKpRenderTga(AndroidKpSimpleState state, const char *header, int32_t fleng,
                        intptr_t dakpframeplace, int32_t dakpbytesperline, int32_t daxres, int32_t dayres)
{
    int32_t i = 0, x, y, pi, xi, yi, x0, x1, y0, y1, xsiz, ysiz, rlestat, colbyte, pixbyte;
    intptr_t p;

    const uint8_t *fptr, *cptr = NULL, *nptr;

    //Ugly and unreliable identification for .TGA!
    if ((fleng < 19) || (header[1]&0xfe)) return -1;
    if ((header[2] >= 12) || (!((1<<header[2])&0xe0e))) return -1;
    if ((header[16]&7) || (header[16] == 0) || (header[16] > 32)) return -1;
    if (header[17]&0xc0) return -1;

    fptr = (uint8_t const *)&header[header[0]+18];
    xsiz = B_LITTLE16(B_UNBUF16(&header[12])); if (xsiz <= 0) return -1;
    ysiz = B_LITTLE16(B_UNBUF16(&header[14])); if (ysiz <= 0) return -1;
    colbyte = ((((int32_t)header[16])+7)>>3);

    if (header[1] == 1)
    {
        pixbyte = ((((int32_t)header[7])+7)>>3);
        cptr = &fptr[-B_LITTLE16(B_UNBUF16(&header[3]))*pixbyte];
        fptr += B_LITTLE16(B_UNBUF16(&header[5]))*pixbyte;
    }
    else pixbyte = colbyte;

    switch (pixbyte)  // For PNGOUT
    {
        case 1:
            (*state.colorType)  = 0;
            (*state.bitDepth)  = 8;
            state.palette[0] = B_LITTLE32(0xff000000);
            for (i = 1; i < 256; i++) state.palette[i] = state.palette[i - 1] + B_LITTLE32(0x10101);
            break;
        case 2:
        case 3: (*state.colorType) = 2; break;
        case 4: (*state.colorType) = 6; break;
    }

    if (!(header[17]&16)) { x0 = 0;      x1 = xsiz; xi = 1; }
    else { x0 = xsiz-1; x1 = -1;   xi =-1; }
    if (header[17]&32) { y0 = 0;      y1 = ysiz; yi = 1; pi = dakpbytesperline; }
    else { y0 = ysiz-1; y1 = -1;   yi =-1; pi =-dakpbytesperline; }
    if (header[2] < 8) rlestat = -2; else rlestat = -1;

    p = y0*dakpbytesperline+dakpframeplace;
    for (y=y0; y!=y1; y+=yi,p+=pi)
        for (x=x0; x!=x1; x+=xi)
        {
            if (rlestat < 128)
            {
                if ((rlestat&127) == 127) { rlestat = (int32_t)fptr[0]; fptr++; }
                if (header[1] == 1)
                {
                    if (colbyte == 1) i = fptr[0];
                    else i = B_LITTLE16(B_UNBUF16(&fptr[0]));
                    nptr = &cptr[i*pixbyte];
                }
                else nptr = fptr;

                switch (pixbyte)
                {
                case 1: i = state.palette[(int32_t)nptr[0]]; break;
                case 2: i = B_LITTLE16(B_UNBUF16(&nptr[0]));
                    i = B_LITTLE32(((i&0x7c00)<<9) + ((i&0x03e0)<<6) + ((i&0x001f)<<3) + 0xff000000);
                    break;
                case 3: i = (B_UNBUF32(&nptr[0])) | B_LITTLE32(0xff000000); break;
                case 4: i = (B_UNBUF32(&nptr[0])); break;
                }
                fptr += colbyte;
            }
            if (rlestat >= 0) rlestat--;

            if (((uint32_t)x < (uint32_t)daxres) && ((uint32_t)y < (uint32_t)dayres))
                B_BUF32((void *) (x*4+p), i);
        }
    return 0;
}

//==============================  TARGA ends =================================
//==============================  BMP begins =================================
//TODO: handle BI_RLE8 and BI_RLE4 (compression types 1&2 respectively)
//                        +---------------+
//                        |  0(2): "BM"   |
// +---------------------+| 10(4): rastoff| +------------------+
// |headsiz=12 (OS/2 1.x)|| 14(4): headsiz| | All new formats: |
//++---------------------++-------------+-+-+------------------+-----------------------+
//| 18(2): xsiz                         | 18(4): xsiz                                  |
//| 20(2): ysiz                         | 22(4): ysiz                                  |
//| 22(2): planes (always 1)            | 26(2): planes (always 1)                     |
//| 24(2): cdim (1,4,8,24)              | 28(2): cdim (1,4,8,16,24,32)                 |
//| if (cdim < 16)                      | 30(4): compression (0,1,2,3!?,4)             |
//|    26(rastoff-14-headsiz): pal(bgr) | 34(4): (bitmap data size+3)&3                |
//|                                     | 46(4): N colors (0=2^cdim)                   |
//|                                     | if (cdim < 16)                               |
//|                                     |    14+headsiz(rastoff-14-headsiz): pal(bgr0) |
//+---------------------+---------------+---------+------------------------------------+
//                      | rastoff(?): bitmap data |
//                      +-------------------------+
int32_t AndroidKpRenderBmp(AndroidKpSimpleState state, const char *buf, int32_t fleng,
                        intptr_t dakpframeplace, int32_t dakpbytesperline, int32_t daxres, int32_t dayres)
{
    int32_t i, j, x, y, x0, x1, y0, y1, rastoff, headsiz, xsiz, ysiz, cdim, comp, cptrinc, *lptr;
    const char *cptr;

    UNREFERENCED_PARAMETER(fleng);

    headsiz = B_UNBUF32(&buf[14]);
    if (headsiz == B_LITTLE32(12)) //OS/2 1.x (old format)
    {
        if (B_UNBUF16(&buf[22]) != B_LITTLE16(1)) return -1;
        xsiz = B_LITTLE16(B_UNBUF16(&buf[18]));
        ysiz = B_LITTLE16(B_UNBUF16(&buf[20]));
        cdim = B_LITTLE16(B_UNBUF16(&buf[24]));
        comp = 0;
    }
    else //All newer formats...
    {
        if (B_UNBUF16(&buf[26]) != B_LITTLE16(1)) return -1;
        xsiz = B_LITTLE32(B_UNBUF32(&buf[18]));
        ysiz = B_LITTLE32(B_UNBUF32(&buf[22]));
        cdim = B_LITTLE16(B_UNBUF16(&buf[28]));
        comp = B_LITTLE32(B_UNBUF32(&buf[30]));
    }
    if ((xsiz <= 0) || (!ysiz)) return -1;
    //cdim must be: (1,4,8,16,24,32)
    if (((uint32_t)(cdim-1) >= (uint32_t)32) || (!((1<<cdim)&0x1010113))) return -1;
    if ((comp != 0) && (comp != 3)) return -1;

    rastoff = B_LITTLE32(B_UNBUF32(&buf[10]));

    if (cdim < 16)
    {
        if (cdim == 2) { state.palette[0] = 0xffffffff; state.palette[1] = B_LITTLE32(0xff000000); }
        if (headsiz == B_LITTLE32(12)) j = 3; else j = 4;
        for (i=0,cptr=&buf[headsiz+14]; cptr<&buf[rastoff]; i++,cptr+=j)
            state.palette[i] = ((B_UNBUF32(&cptr[0]))|B_LITTLE32(0xff000000));
        (*state.colorType) = 3; (*state.bitDepth) = (int8_t)cdim; (*state.paletteLength) = i; //For PNGOUT
    }
    else if (!(cdim&15))
    {
        (*state.colorType) = 2;
        switch (cdim)
        {
        case 16: state.palette[0] = 10; state.palette[1] = 5; state.palette[2] = 0; state.palette[3] = 5; state.palette[4] = 5; state.palette[5] = 5; break;
        case 32: state.palette[0] = 16; state.palette[1] = 8; state.palette[2] = 0; state.palette[3] = 8; state.palette[4] = 8; state.palette[5] = 8; break;
        }
        if (comp == 3) //BI_BITFIELD (RGB masks)
        {
            for (i=0; i<3; i++)
            {
                j = B_UNBUF32(&buf[headsiz+(i<<2)+14]);
                for (state.palette[i]=0; state.palette[i]<32; state.palette[i]++)
                {
                    if (j&1) break;
                    j = (((uint32_t)j)>>1);
                }
                for (state.palette[i+3]=0; state.palette[i+3]<32; state.palette[i+3]++)
                {
                    if (!(j&1)) break;
                    j = (((uint32_t)j)>>1);
                }
            }
        }
        state.palette[0] = 24-(state.palette[0]+state.palette[3]);
        state.palette[1] = 16-(state.palette[1]+state.palette[4]);
        state.palette[2] =  8-(state.palette[2]+state.palette[5]);
        state.palette[3] = (-(1<<(24-state.palette[3]))&0x00ff0000);
        state.palette[4] = (-(1<<(16-state.palette[4]))&0x0000ff00);
        state.palette[5] = (-(1<<(8-state.palette[5]))&0x000000ff);
    }

    cptrinc = (((xsiz*cdim+31)>>3)&~3); cptr = &buf[rastoff];
    if (ysiz < 0) { ysiz = -ysiz; }
    else { cptr = &cptr[(ysiz-1)*cptrinc]; cptrinc = -cptrinc; }

    x0 = 0; x1 = xsiz;
    y0 = 0; y1 = ysiz;
    if (x1 > daxres) x1 = daxres;
    for (y=y0; y<y1; y++,cptr=&cptr[cptrinc])
    {
        if ((uint32_t)y >= (uint32_t)dayres) continue;
        lptr = (int32_t *)(y*dakpbytesperline+dakpframeplace);
        switch (cdim)
        {
        case  1: for (x=x0; x<x1; x++) lptr[x] = state.palette[(int32_t)((cptr[x>>3]>>((x&7)^7))&1)]; break;
        case  4: for (x=x0; x<x1; x++) lptr[x] = state.palette[(int32_t)((cptr[x>>1]>>(((x&1)^1)<<2))&15)]; break;
        case  8: for (x=x0; x<x1; x++) lptr[x] = state.palette[(int32_t)(cptr[x])]; break;
        case 16: for (x=x0; x<x1; x++)
                {
                    i = ((int32_t)(B_UNBUF16(&cptr[x<<1])));
                    lptr[x] = (klrotl(i,state.palette[0])&state.palette[3]) +
                              (klrotl(i,state.palette[1])&state.palette[4]) +
                              (klrotl(i,state.palette[2])&state.palette[5]) + B_LITTLE32(0xff000000);
                } break;
        case 24: for (x=x0; x<x1; x++) lptr[x] = ((B_UNBUF32(&cptr[x*3]))|B_LITTLE32(0xff000000)); break;
        case 32: for (x=x0; x<x1; x++)
                {
                    i = (B_UNBUF32(&cptr[x<<2]));
                    lptr[x] = (klrotl(i,state.palette[0])&state.palette[3]) +
                              (klrotl(i,state.palette[1])&state.palette[4]) +
                              (klrotl(i,state.palette[2])&state.palette[5]) + B_LITTLE32(0xff000000);
                } break;
        }

    }
    return 0;
}
//===============================  BMP ends ==================================
//==============================  PCX begins =================================
//Note: currently only supports 8 and 24 bit PCX
int32_t AndroidKpRenderPcx(AndroidKpSimpleState state, const char *buf, int32_t fleng,
                        intptr_t dakpframeplace, int32_t dakpbytesperline, int32_t daxres, int32_t dayres)
{
    int32_t  j, x, y, nplanes, x0, x1, y0, y1, bpl, xsiz, ysiz;
    intptr_t p,i;
    uint8_t c;
    uint8_t const *cptr;

    if (B_UNBUF32(buf) != B_LITTLE32(0x0801050au)) return -1;
    xsiz = B_LITTLE16(B_UNBUF16(&buf[ 8]))-B_LITTLE16(B_UNBUF16(&buf[4]))+1; if (xsiz <= 0) return -1;
    ysiz = B_LITTLE16(B_UNBUF16(&buf[10]))-B_LITTLE16(B_UNBUF16(&buf[6]))+1; if (ysiz <= 0) return -1;
    //buf[3]: bpp/plane:{1,2,4,8}
    nplanes = buf[65]; //nplanes*bpl bytes per scanline; always be decoding break at the end of scan line
    bpl = B_LITTLE16(B_UNBUF16(&buf[66])); //#bytes per scanline. Must be EVEN. May have unused data.
    if (nplanes == 1)
    {
        //if (buf[fleng-769] != 12) return -1; //Some PCX are buggy!
        cptr = (uint8_t const *)&buf[fleng-768];
        for (i=0; i<256; i++)
        {
            state.palette[i] = (((int32_t)cptr[0])<<16) +
                        (((int32_t)cptr[1])<< 8) +
                        (((int32_t)cptr[2])) + B_LITTLE32(0xff000000);
            cptr += 3;
        }
        (*state.colorType) = 3; (*state.bitDepth) = 8; (*state.paletteLength) = 256; //For PNGOUT
    }
    else if (nplanes == 3)
    {
        (*state.colorType) = 2;

        //Make sure background is opaque (since 24-bit PCX renderer doesn't do it)
        x0 = 0; x1 = min(xsiz,daxres);
        y0 = 0; y1 = min(ysiz,dayres);
        i = y0*dakpbytesperline + dakpframeplace+3;
        for (y=y0; y<y1; y++,i+=dakpbytesperline)
            for (x=x0; x<x1; x++) *(char *)((x<<2)+i) = 255;
    }

    x = x0 = 0; x1 = xsiz;
    y = y0 = 0; y1 = ysiz;
    cptr = (uint8_t const *)&buf[128];
    p = y*dakpbytesperline+dakpframeplace;

    if (bpl > xsiz) { daxres = min(daxres,x1); x1 += bpl-xsiz; }

    j = nplanes-1; daxres <<= 2; x0 <<= 2; x1 <<= 2; x <<= 2; x += j;
    if (nplanes == 1) //8-bit PCX
    {
        do
        {
            c = *cptr++; if (c < 192) i = 1; else { i = (c&63); c = *cptr++; }
            j = state.palette[(int32_t)c];
            for (; i; i--)
            {
                if ((uint32_t)y < (uint32_t)dayres)
                    if ((uint32_t)x < (uint32_t)daxres) B_BUF32((void *) (x+p), j);
                x += 4; if (x >= x1) { x = x0; y++; p += dakpbytesperline; }
            }
        }
        while (y < y1);
    }
    else if (nplanes == 3) //24-bit PCX
    {
        do
        {
            c = *cptr++; if (c < 192) i = 1; else { i = (c&63); c = *cptr++; }
            for (; i; i--)
            {
                if ((uint32_t)y < (uint32_t)dayres)
                    if ((uint32_t)x < (uint32_t)daxres) *(char *)(x+p) = c;
                x += 4; if (x >= x1) { j--; if (j < 0) { j = 3-1; y++; p += dakpbytesperline; } x = x0+j; }
            }
        }
        while (y < y1);
    }

    return 0;
}

//===============================  PCX ends ==================================

// GIF LZW decoder. All dictionary and bit-buffer state is caller-owned.
int32_t AndroidKpRenderGif(AndroidKpSimpleState state, AndroidKpGifScratch scratch, const char *kfilebuf, int32_t kfilelength,
                        intptr_t dakpframeplace, int32_t dakpbytesperline, int32_t daxres, int32_t dayres)
{
    int32_t i, x, y, xsiz, ysiz, yinc, xend, xspan, yspan, currstr, numbitgoal;
    int32_t lzcols, dat, blocklen, bitcnt, xoff, transcol;
    intptr_t yoff;
    char numbits, startnumbits, chunkind, ilacefirst;
    const uint8_t *ptr, *cptr = NULL;
    int32_t daglobxoffs = 0, daglobyoffs = 0;

    UNREFERENCED_PARAMETER(kfilelength);

    (*state.colorType) = 3; (*state.bitDepth) = 8; //For PNGOUT

    if ((kfilebuf[0] != 'G') || (kfilebuf[1] != 'I') || (kfilebuf[2] != 'F')) return -1;
    (*state.paletteLength) = (1<<((kfilebuf[10]&7)+1));
    ptr = (uint8_t const *)&kfilebuf[13];
    if (kfilebuf[10]&128) { cptr = ptr; ptr += (*state.paletteLength)*3; }
    transcol = -1;
    while ((chunkind = *ptr++) == '!')
    {
        //! 0xf9 leng flags ? ? transcol
        if (ptr[0] == 0xf9) { if (ptr[2]&1) transcol = (int32_t)(((uint8_t)ptr[5])); }
        ptr++;
        do { i = *ptr++; ptr += i; }
        while (i);
    }
    if (chunkind != ',') return -1;

    xoff = B_LITTLE16(B_UNBUF16(&ptr[0]));
    yoff = B_LITTLE16(B_UNBUF16(&ptr[2]));
    xspan = B_LITTLE16(B_UNBUF16(&ptr[4]));
    yspan = B_LITTLE16(B_UNBUF16(&ptr[6])); ptr += 9;
    if (ptr[-1]&64) { yinc = 8; ilacefirst = 1; }
    else { yinc = 1; ilacefirst = 0; }
    if (ptr[-1]&128)
    {
        (*state.paletteLength) = (1<<((ptr[-1]&7)+1));
        cptr = ptr; ptr += (*state.paletteLength)*3;
    }

    for (i=0; i<(*state.paletteLength); i++)
        state.palette[i] = B_LITTLE32((((int32_t)cptr[i*3])<<16) + (((int32_t)cptr[i*3+1])<<8) + ((int32_t)cptr[i*3+2]) + 0xff000000);
    for (; i<256; i++) state.palette[i] = B_LITTLE32(0xff000000);
    if (transcol >= 0) state.palette[transcol] &= B_LITTLE32(~0xff000000);

    //Handle GIF files with different logical&image sizes or non-0 offsets (added 05/15/2004)
    xsiz = B_LITTLE16(B_UNBUF16(&kfilebuf[6]));
    ysiz = B_LITTLE16(B_UNBUF16(&kfilebuf[8]));
    if ((xoff != 0) || (yoff != 0) || (xsiz != xspan) || (ysiz != yspan))
    {
        daglobxoffs += xoff; //Offset bitmap image by extra amount
        daglobyoffs += yoff;
    }

    xspan += daglobxoffs;
    yspan += daglobyoffs;  //UGLY HACK
    y = daglobyoffs;
    if ((uint32_t)y < (uint32_t)dayres)
        { yoff = y*dakpbytesperline+dakpframeplace; x = daglobxoffs; xend = xspan; }
    else
        { x = daglobxoffs+0x80000000; xend = xspan+0x80000000; }

    lzcols = (1<<(*ptr)); startnumbits = (uint8_t)((*ptr)+1); ptr++;
    for (i=lzcols-1; i>=0; i--) { scratch.suffix[i] = (uint8_t)(scratch.prefix[i] = i); }
    currstr = lzcols+2; numbits = startnumbits; numbitgoal = (lzcols<<1);
    blocklen = *ptr++;
    Bmemcpy(scratch.filbuffer,ptr,blocklen); ptr += blocklen;
    bitcnt = 0;
    while (1)
    {
        dat = (B_LITTLE32(B_UNBUF32(&scratch.filbuffer[bitcnt>>3]))>>(bitcnt&7)) & (numbitgoal-1);
        bitcnt += numbits;
        if ((bitcnt>>3) > blocklen-3)
        {
            B_BUF16(scratch.filbuffer, B_UNBUF16(&scratch.filbuffer[bitcnt>>3]));
            i = blocklen-(bitcnt>>3);
            blocklen = (int32_t)*ptr++;
            Bmemcpy(&scratch.filbuffer[i],ptr,blocklen); ptr += blocklen;
            bitcnt &= 7; blocklen += i;
        }
        if (dat == lzcols)
        {
            currstr = lzcols+2; numbits = startnumbits; numbitgoal = (lzcols<<1);
            continue;
        }
        if ((currstr == numbitgoal) && (numbits < 12))
            { numbits++; numbitgoal <<= 1; }

        scratch.prefix[currstr] = dat;
        for (i=0; dat>=lzcols; dat=scratch.prefix[dat]) scratch.tempstack[i++] = scratch.suffix[dat];
        scratch.tempstack[i] = (uint8_t)scratch.prefix[dat];
        scratch.suffix[currstr-1] = scratch.suffix[currstr] = (uint8_t)dat;

        for (; i>=0; i--)
        {
            if ((uint32_t)x < (uint32_t)daxres)
                B_BUF32((void *) (yoff+(x<<2)), state.palette[(int32_t)scratch.tempstack[i]]);
            x++;
            if (x == xend)
            {
                y += yinc;
                if (y >= yspan)
                    switch (yinc)
                    {
                    case 8: if (!ilacefirst) { y = daglobyoffs+2; yinc = 4; break; }
                        ilacefirst = 0; y = daglobyoffs+4; yinc = 8; break;
                    case 4: y = daglobyoffs+1; yinc = 2; break;
                    case 2: case 1: return 0;
                    }
                if ((uint32_t)y < (uint32_t)dayres)
                    { yoff = y*dakpbytesperline+dakpframeplace; x = daglobxoffs; xend = xspan; }
                else
                    { x = daglobxoffs+0x80000000; xend = xspan+0x80000000; }
            }
        }
        currstr++;
    }
}


// Metadata-only KPLIB dimension probe. Use bounded offsets instead of native
// unaligned pointers or unchecked chunk-length pointer arithmetic.
extern "C" void AndroidKpGetDim(const char *buf, int32_t length, int32_t *width,
                                int32_t *height, int32_t enableCel, int32_t enableDds)
{
    *width = *height = 0;
    if (length < 16 || !buf) return;
    auto const *b = reinterpret_cast<uint8_t const *>(buf);
    auto le16 = [](uint8_t const *p) -> uint32_t { return p[0] | (uint32_t(p[1]) << 8); };
    auto le32 = [&](uint8_t const *p) -> uint32_t { return le16(p) | (le16(p+2) << 16); };
    auto be16 = [](uint8_t const *p) -> uint32_t { return (uint32_t(p[0]) << 8) | p[1]; };
    auto be32 = [&](uint8_t const *p) -> uint32_t { return (be16(p) << 16) | be16(p+2); };
    const size_t n = length;
    if (le16(b) == 0x5089)
    {
        if (le32(b) != 0x474e5089 || le32(b+4) != 0x0a1a0a0d) return;
        for (size_t off = 8; off < n-16; )
        {
            if (le32(b+off+4) == 0x52444849)
            {
                *width = int32_t(be32(b+off+8)); *height = int32_t(be32(b+off+12)); return;
            }
            const uint32_t chunk = be32(b+off);
            // A complete preceding chunk includes length, type and CRC.
            if (chunk > n-off-12) return;
            off += size_t(chunk) + 12;
        }
    }
    else if (le16(b) == 0xd8ff)
    {
        for (size_t off = 2; off < n-8; )
        {
            if (b[off] != 0xff || b[off+1] == 0xff) { ++off; continue; }
            if (uint32_t(b[off+1]-0xc0) < 3)
            {
                *height = be16(b+off+5); *width = be16(b+off+7); return;
            }
            const uint32_t segment = be16(b+off+2);
            if (segment > n-off-2) return;
            off += size_t(segment) + 2;
        }
    }
    else if (b[0]=='G' && b[1]=='I' && b[2]=='F')
    {
        *width=le16(b+6); *height=le16(b+8);
    }
    else if (b[0]=='B' && b[1]=='M')
    {
        if (n < 18) return;
        if (le32(b+14)==12)
        {
            if (n<24 || le16(b+22)!=1) return;
            *width=le16(b+18); *height=le16(b+20);
        }
        else
        {
            if (n<28 || le16(b+26)!=1) return;
            *width=int32_t(le32(b+18)); *height=int32_t(le32(b+22));
        }
    }
    else if (le32(b)==0x0801050a)
    {
        *width=int32_t(le16(b+8))-int32_t(le16(b+4))+1;
        *height=int32_t(le16(b+10))-int32_t(le16(b+6))+1;
    }
    else if (enableCel && b[0]==0x19 && b[1]==0x91 && b[10]==8 && b[11]==0)
    {
        *width=le16(b+2); *height=le16(b+4);
    }
    else if (enableDds && le32(b)==0x20534444 && le32(b+4)==124)
    {
        if (n<20) return;
        *width=int32_t(le32(b+16)); *height=int32_t(le32(b+12));
    }
    else if (n>=19 && !(b[1]&0xfe) && b[2]<12 && ((1<<b[2])&0xe0e) &&
             !(b[16]&7) && b[16]!=0 && b[16]<=32 && !(b[17]&0xc0))
    {
        *width=le16(b+12); *height=le16(b+14);
    }
}
