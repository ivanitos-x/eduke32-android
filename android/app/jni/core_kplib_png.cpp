// KPLIB PNG and DEFLATE kernels by Ken Silverman (1998-2008).
// Original table generation, Adam7 pass setup and filter/raster math retained.
// Decoder, VFS, ZIP state, bitstream cursors, buffers and metadata remain client-owned.
#include "compat.h"
#include "android_kplib_png.h"

static CONSTEXPR const int32_t pow2mask[32] =
{
    0x00000000,0x00000001,0x00000003,0x00000007,
    0x0000000f,0x0000001f,0x0000003f,0x0000007f,
    0x000000ff,0x000001ff,0x000003ff,0x000007ff,
    0x00000fff,0x00001fff,0x00003fff,0x00007fff,
    0x0000ffff,0x0001ffff,0x0003ffff,0x0007ffff,
    0x000fffff,0x001fffff,0x003fffff,0x007fffff,
    0x00ffffff,0x01ffffff,0x03ffffff,0x07ffffff,
    0x0fffffff,0x1fffffff,0x3fffffff,0x7fffffff,
};
static inline int32_t bitrev(int32_t b, int32_t c)
{
    int32_t i, j;
    for (i=1,j=0,c=(1<<c); i<c; i+=i) { j += j; if (b&i) j++; }
    return j;
}


extern "C" void AndroidKpQuickHuffman(const int32_t *hitab, const int32_t *hbmax, int32_t *qhval, uint8_t *qhbit, int32_t numbits)
{
    int32_t i, j, k, n, r;

    //r is the bit reverse of i. Ex: if: i = 1011100111, r = 1110011101
    i = r = 0;
    for (n=1; n<=numbits; n++)
        for (k=hbmax[n-1]; k<hbmax[n]; k++)
            for (j=i+pow2mask[numbits-n]; i<=j; i++)
            {
                r = bitrev(i,numbits);
                qhval[r] = hitab[k];
                qhbit[r] = (uint8_t)n;
            }
    for (j=pow2mask[numbits]; i<=j; i++)
    {
        r = bitrev(i,numbits);

        //k = 0;
        //for(n=0;n<numbits;n++)
        //   k = (k<<1) + ((r>>n)&1) + hbmax[n]-hbmax[n+1];
        //
        //n = numbits;
        //k = hbmax[n]-r;
        //
        //j = peekbits(LOGQHUFSIZ); i = qhufval[j]; j = qhufbit[j];
        //
        //i = j = 0;
        //do
        //{
        //   i = (i<<1)+getbits(1)+nbuf0[j]-nbuf0[j+1]; j++;
        //} while (i >= 0);
        //i = ibuf0[nbuf0[j]+i];
        //qhval[r] = k;

        qhbit[r] = 0; //n-32;
    }

    //   //hufgetsym_skipb related code:
    //for(k=n=0;n<numbits;n++) k = (k<<1)+hbmax[n]-hbmax[n+1];
    //return k;
}

//inbuf[inum] : Bit length of each symbol
//inum        : Number of indices
//hitab[inum] : Indices from size-ordered list to original symbol
//hbmax[0-31] : Highest index (+1) of n-bit symbol

extern "C" void AndroidKpHuffman(const int32_t *inbuf, int32_t inum, int32_t *hitab, int32_t *hbmax)
{
    int32_t i, tbuf[31], *tbufptr, *hbmaxptr;

    Bmemset(tbuf, 0, sizeof(tbuf));
    for (i=inum-1; i>=0; i--) tbuf[inbuf[i]]++;
    tbuf[0] = hbmax[0] = 0; //Hack to remove symbols of length 0?
    for (i=0; i<28; i += 4)
    {
        tbufptr = &tbuf[i];
        hbmaxptr = &hbmax[i];

        *(hbmaxptr+1) = *hbmaxptr     + *tbufptr;
        *(hbmaxptr+2) = *(hbmaxptr+1) + *(tbufptr+1);
        *(hbmaxptr+3) = *(hbmaxptr+2) + *(tbufptr+2);
        *(hbmaxptr+4) = *(hbmaxptr+3) + *(tbufptr+3);
    }

    tbufptr = &tbuf[i];
    hbmaxptr = &hbmax[i];

    *(hbmaxptr+1) = *hbmaxptr     + *tbufptr;
    *(hbmaxptr+2) = *(hbmaxptr+1) + *(tbufptr+1);
    *(hbmaxptr+3) = *(hbmaxptr+2) + *(tbufptr+2);

    for (i=0; i<inum; i++) if (inbuf[i]) hitab[hbmax[inbuf[i]]++] = i;
}

extern "C" int32_t AndroidKpPngInitPass(const AndroidKpPngState *context)  //Interlaced images have 7 "passes", non-interlaced have 1
{
    const AndroidKpPngState &state = *context;
    int32_t i, j, k;

    do
    {
        i = (state.intlac<<2);
        state.ixoff = ((0x04020100>>i)&15);
        state.iyoff = ((0x00402010>>i)&15);
        if (((state.ixoff >= state.xsiz) || (state.iyoff >= state.ysiz)) && (state.intlac >= 2)) { i = -1; state.intlac--; }
    }
    while (i < 0);
    j = ((0x33221100>>i)&15); state.ixstp = (1<<j);
    k = ((0x33322110>>i)&15); state.iystp = (1<<k);

    //state.xsiz=12      0123456789ab
    //j=3,state.ixoff=0  0       1       ((12+(1<<3)-1 - 0)>>3) = 2
    //j=3,state.ixoff=4      2           ((12+(1<<3)-1 - 4)>>3) = 1
    //j=2,state.ixoff=2    3   4   5     ((12+(1<<2)-1 - 2)>>2) = 3
    //j=1,state.ixoff=1   6 7 8 9 a b    ((12+(1<<1)-1 - 1)>>1) = 6
    state.ixsiz = ((state.xsiz+state.ixstp-1-state.ixoff)>>j); //It's confusing! See the above example.
    state.nbpl = (state.kp_bytesperline<<k);

    //Initialize this to make filters fast:
    state.xsizbpl = ((0x04021301>>(state.kcoltype<<2))&15)*state.ixsiz;
    switch (state.bitdepth)
    {
    case 1: state.xsizbpl = ((state.xsizbpl+7)>>3); break;
    case 2: state.xsizbpl = ((state.xsizbpl+3)>>2); break;
    case 4: state.xsizbpl = ((state.xsizbpl+1)>>1); break;
    }

    Bmemset(state.olinbuf,0,(state.xsizbpl+1)*sizeof(state.olinbuf[0]));
    B_BUF32(&state.opixbuf0[0], 0);
    B_BUF32(&state.opixbuf1[0], 0);
    state.xplc = state.xsizbpl; state.yplc = state.iyoff; state.xm = 0; state.filt = -1;

    i = state.ixoff; i = (((-(i>=0))|(state.ixstp-1))&i);
    k = (((-(state.yplc>=0))|(state.iystp-1))&state.yplc);
    state.nfplace = k*state.kp_bytesperline + (i<<2) + state.kp_frameplace;

    //Precalculate x-clipping to screen borders (speeds up putbuf)
    //Equation: (0 <= xr <= state.ixsiz) && (0 <= xr*state.ixstp+globxoffs+state.ixoff <= state.kp_xres)
    state.xr0 = max((-state.ixoff+(1<<j)-1)>>j,0);
    state.xr1 = min((state.kp_xres-state.ixoff+(1<<j)-1)>>j,state.ixsiz);
    state.xr0 = state.ixsiz-state.xr0;
    state.xr1 = state.ixsiz-state.xr1;

    if (state.kcoltype == 4) { state.xr0 = state.xr0*2;   state.xr1 = state.xr1*2;   }
    else if (state.kcoltype == 2) { state.xr0 = state.xr0*3-2; state.xr1 = state.xr1*3-2; }
    else if (state.kcoltype == 6) { state.xr0 = state.xr0*4-2; state.xr1 = state.xr1*4-2; }
    else
    {
        switch (state.bitdepth)
        {
        case 1: state.xr0 += ((-state.ixsiz)&7)+7;
            state.xr1 += ((-state.ixsiz)&7)+7; break;
        case 2: state.xr0 = ((state.xr0+((-state.ixsiz)&3)+3)<<1);
            state.xr1 = ((state.xr1+((-state.ixsiz)&3)+3)<<1); break;
        case 4: state.xr0 = ((state.xr0+((-state.ixsiz)&1)+1)<<2);
            state.xr1 = ((state.xr1+((-state.ixsiz)&1)+1)<<2); break;
        }
    }
    state.ixstp <<= 2;
    return 0;
}

static inline int32_t Paeth686(const AndroidKpPngState &state, int32_t const a, int32_t const b, int32_t c)
{
    int32_t const * const ptr = &state.abstab10[(c - a) - (b - 512)];
    int32_t const esi = *(ptr + b);
    int32_t edi = *(ptr + c);
    if (edi >= esi) edi = esi, c = b;
    return (edi < *(ptr + a)) ? c : a;
}

static inline void rgbhlineasm(const AndroidKpPngState &state, int32_t x, int32_t xr1, intptr_t p, int32_t ixstp)
{
    if (!state.trnsrgb)
    {
        for (; x>xr1; p+=ixstp,x-=3) B_BUF32((void *) p, (B_UNBUF32(&state.olinbuf[x]))|B_LITTLE32(0xff000000));
        return;
    }
    for (; x>xr1; p+=ixstp,x-=3)
    {
        int32_t i = (B_UNBUF32(&state.olinbuf[x]))|B_LITTLE32(0xff000000);
        if (i == state.trnsrgb) i &= B_LITTLE32(0xffffff);
        B_BUF32((void *) p, i);
    }
}

static inline void pal8hlineasm(const AndroidKpPngState &state, int32_t x, int32_t xr1, intptr_t p, int32_t ixstp)
{
    for (; x>xr1; p+=ixstp,x--) B_BUF32((void *) p, state.palcol[state.olinbuf[x]]);
}


extern "C" void AndroidKpPngPutBuffer(const AndroidKpPngState *context, const uint8_t *buf, int32_t leng)
{
    const AndroidKpPngState &state = *context;
    int32_t i;
    intptr_t p;

    if (state.filt < 0)
    {
        if (leng <= 0) return;
        state.filt = buf[0];
        if (state.filter1st < 0) state.filter1st = state.filt; else state.filterest |= (1<<state.filt);
        i = 1;
    }
    else i = 0;

    while (i < leng)
    {
        int32_t x = i+state.xplc; if (x > leng) x = leng;
        switch (state.filt)
        {
        case 0:
                while (i < x) { state.olinbuf[state.xplc--] = buf[i++]; }
            break;
        case 1:
                while (i < x)
                {
                    state.olinbuf[state.xplc--] = (uint8_t)(state.opixbuf1[state.xm] += buf[i++]);
                    state.xm = state.xmn[state.xm];
                }
            break;
        case 2:
                while (i < x) { state.olinbuf[state.xplc--] += (uint8_t)buf[i++]; }
            break;
        case 3:
                while (i < x)
                {
                    state.opixbuf1[state.xm] = state.olinbuf[state.xplc] = (uint8_t)(((state.opixbuf1[state.xm]+state.olinbuf[state.xplc])>>1)+buf[i++]);
                    state.xm = state.xmn[state.xm]; state.xplc--;
                }
            break;
        case 4:
                while (i < x)
                {
                    state.opixbuf1[state.xm] = (uint8_t)(Paeth686(state, state.opixbuf1[state.xm],state.olinbuf[state.xplc],state.opixbuf0[state.xm])+buf[i++]);
                    state.opixbuf0[state.xm] = state.olinbuf[state.xplc];
                    state.olinbuf[state.xplc--] = state.opixbuf1[state.xm];
                    state.xm = state.xmn[state.xm];
                }
            break;
        }

        if (state.xplc > 0) return;

        //Draw line!
        if ((uint32_t)state.yplc < (uint32_t)state.kp_yres)
        {
            x = state.xr0; p = state.nfplace;
            switch (state.kcoltype)
            {
            case 2: rgbhlineasm(state, x,state.xr1,p,state.ixstp); break;
            case 4:
                    for (; x>state.xr1; p+=state.ixstp,x-=2)
                        B_BUF32((void *) p, (state.palcol[state.olinbuf[x]]&B_LITTLE32(0xffffff))|B_BIG32((int32_t)state.olinbuf[x-1]));
                break;
            case 6:
                    for (; x>state.xr1; p+=state.ixstp,x-=4)
                    {
                        *(char *)(p) = state.olinbuf[x  ];   //B
                        *(char *)(p+1) = state.olinbuf[x+1]; //G
                        *(char *)(p+2) = state.olinbuf[x+2]; //R
                        *(char *)(p+3) = state.olinbuf[x-1]; //A
                    }
                break;
            default:
                    switch (state.bitdepth)
                    {
                    case 1: for (; x>state.xr1; p+=state.ixstp,x--) B_BUF32((void *) p, state.palcol[state.olinbuf[x>>3]>>(x&7)]); break;
                    case 2: for (; x>state.xr1; p+=state.ixstp,x-=2) B_BUF32((void *) p, state.palcol[state.olinbuf[x>>3]>>(x&6)]); break;
                    case 4: for (; x>state.xr1; p+=state.ixstp,x-=4) B_BUF32((void *) p, state.palcol[state.olinbuf[x>>3]>>(x&4)]); break;
                    case 8: pal8hlineasm(state, x,state.xr1,p,state.ixstp); break; //for(;x>state.xr1;p+=state.ixstp,x-- ) B_BUF32((void *) p, state.palcol[state.olinbuf[x]]); break;
                    }
                break;
            }
            state.nfplace += state.nbpl;
        }

        B_BUF32(&state.opixbuf0[0], 0);
        B_BUF32(&state.opixbuf1[0], 0);
        state.xplc = state.xsizbpl; state.yplc += state.iystp;
        if ((state.intlac) && (state.yplc >= state.ysiz)) { state.intlac--; AndroidKpPngInitPass(context); }
        if (i < leng)
        {
            state.filt = buf[i++];
            if (state.filter1st < 0) state.filter1st = state.filt; else state.filterest |= (1<<state.filt);
        }
        else state.filt = -1;
    }
}

extern "C" void AndroidKpPngInitTables(int32_t (*hxbit)[2], int32_t *abstab10)
{
    int32_t i, j, k;

    //hxbit[0-58][0-1] is a combination of 4 different tables:
    //   1st parameter: [0-29] are distances, [30-58] are lengths
    //   2nd parameter: [0]: extra bits, [1]: base number

    j = 1; k = 0;
    for (i=0; i<30; i++)
    {
        hxbit[i][1] = j; j += (1<<k);
        hxbit[i][0] = k; k += ((i&1) && (i >= 2));
    }
    j = 3; k = 0;
    for (i=257; i<285; i++)
    {
        hxbit[i+30-257][1] = j; j += (1<<k);
        hxbit[i+30-257][0] = k; k += ((!(i&3)) && (i >= 264));
    }
    hxbit[285+30-257][1] = 258; hxbit[285+30-257][0] = 0;

    for (i=0; i<512; i++) abstab10[512+i] = abstab10[512-i] = i;
}


extern "C" void AndroidKpDeflateBuildTables(int32_t btype, const AndroidKpDeflateTables *state,
                                             int32_t (*readBits)(int32_t))
{
    auto const &t = *state;
    int32_t i, j, k, hlit, hdist;
    if (btype == 1)
    {
        hlit = 288; hdist = 32; i = 0;
        for (; i<144; i++) t.clen[i] = 8;
        for (; i<256; i++) t.clen[i] = 9;
        for (; i<280; i++) t.clen[i] = 7;
        for (; i<288; i++) t.clen[i] = 8;
        for (; i<320; i++) t.clen[i] = 5;
    }
    else
    {
        hlit = readBits(5)+257; hdist = readBits(5)+1; j = readBits(4)+4;
        for (i=0; i<j; i++) t.cclen[t.ccind[i]] = readBits(3);
        for (; i<19; i++) t.cclen[t.ccind[i]] = 0;
        AndroidKpHuffman(t.cclen,19,t.ibuf0,t.nbuf0);

        j = 0; k = hlit+hdist;
        while (j < k)
        {
            int32_t v = 0, n = 0;
            do { v = (v<<1)+readBits(1)+t.nbuf0[n]-t.nbuf0[n+1]; n++; } while (v >= 0);
            i = t.ibuf0[t.nbuf0[n]+v];
            if (i < 16) { t.clen[j++] = i; continue; }
            if (i == 16)
                { for (i=readBits(2)+3; i; i--) { t.clen[j] = t.clen[j-1]; j++; } }
            else
            {
                if (i == 17) i = readBits(3)+3; else i = readBits(7)+11;
                for (; i; i--) t.clen[j++] = 0;
            }
        }
    }
    AndroidKpHuffman(t.clen,hlit,t.ibuf0,t.nbuf0);
    AndroidKpQuickHuffman(t.ibuf0,t.nbuf0,t.qhufval0,t.qhufbit0,t.quickBits0);
    AndroidKpHuffman(&t.clen[hlit],hdist,t.ibuf1,t.nbuf1);
    AndroidKpQuickHuffman(t.ibuf1,t.nbuf1,t.qhufval1,t.qhufbit1,t.quickBits1);
}

extern "C" int32_t AndroidKpPngReadMetadata(const AndroidKpPngMetadataState *state,
    int32_t (*divide)(int32_t,int32_t), void (*unexpectedTransparency)())
{
    const auto &s = *state;
    auto &filptr = s.filptr;
    auto &leng = s.leng, &xsiz = s.xsiz, &ysiz = s.ysiz, &intlac = s.intlac;
    auto &paleng = s.paleng, &bakcol = s.bakcol, &bakr = s.bakr, &bakg = s.bakg, &bakb = s.bakb;
    auto &trnsrgb = s.trnsrgb, &filter1st = s.filter1st, &filterest = s.filterest;
    auto &bitdepth = s.bitdepth, &kcoltype = s.kcoltype;
    auto *palcol = s.palcol;
    int32_t i, j, k;
    trnsrgb = 0; filter1st = -1; filterest = 0;

    while (1)
    {
        leng = B_BIG32(B_UNBUF32(&filptr[0])); i = B_UNBUF32(&filptr[4]);
        filptr = &filptr[8];

        if (i == B_LITTLE32(0x52444849)) //IHDR (must be first)
        {
            xsiz = B_BIG32(B_UNBUF32(&filptr[0])); if (xsiz <= 0) return -1;
            ysiz = B_BIG32(B_UNBUF32(&filptr[4])); if (ysiz <= 0) return -1;
            bitdepth = filptr[8]; if (!((1<<bitdepth)&0x116)) return -1; //"Bit depth not supported"
            kcoltype = filptr[9]; if (!((1<<kcoltype)&0x5d)) return -1; //"Color type not supported"
            if (filptr[10]) return -1; //"Only *flate is supported"
            if (filptr[11]) return -1; //"Filter not supported"
            if (filptr[12] >= 2) return -1; //"Unsupported interlace type"
            intlac = filptr[12]*7; //0=no interlace/1=Adam7 interlace

            //Save code by making grayscale look like a palette color scheme
            if ((!kcoltype) || (kcoltype == 4))
            {
                j = 0xff000000; k = (divide(255, ((1<<bitdepth)-1)))*0x10101;
                paleng = (1<<bitdepth);
                for (i=0; i<paleng; i++,j+=k) palcol[i] = B_LITTLE32(j);
            }
        }
        else if (i == B_LITTLE32(0x45544c50)) //PLTE (must be before IDAT)
        {
            paleng = leng/3;
            for (i=paleng-1; i>=0; i--) palcol[i] = B_LITTLE32((B_BIG32(B_UNBUF32(&filptr[i*3]))>>8)|0xff000000);
        }
        else if (i == B_LITTLE32(0x44474b62)) //bKGD (must be after PLTE and before IDAT)
        {
            switch (kcoltype)
            {
            case 0: case 4:
                        bakcol = (((int32_t)filptr[0]<<8)+(int32_t)filptr[1])*divide(255, ((1<<bitdepth)-1));
                bakcol = bakcol*0x10101+0xff000000; break;
            case 2: case 6:
                        if (bitdepth == 8)
                            { bakcol = (((int32_t)filptr[1])<<16)+(((int32_t)filptr[3])<<8)+((int32_t)filptr[5])+0xff000000; }
                        else
                        {
                            for (i=0,bakcol=0xff000000; i<3; i++)
                                bakcol += divide(((((int32_t)filptr[i<<1])<<8)+((int32_t)filptr[(i<<1)+1])), 257)<<(16-(i<<3));
                        }
                break;
            case 3:
                    bakcol = palcol[filptr[0]]; break;
            }
            bakr = ((bakcol>>16)&255);
            bakg = ((bakcol>>8)&255);
            bakb = (bakcol&255);
            bakcol = B_LITTLE32(bakcol);
        }
        else if (i == B_LITTLE32(0x534e5274)) //tRNS (must be after PLTE and before IDAT)
        {
            switch (kcoltype)
            {
            case 0:
                    if (bitdepth <= 8)
                        palcol[(int32_t)filptr[1]] &= B_LITTLE32(0xffffff);
                //else {} // /c0 /d16 not yet supported
                break;
            case 2:
                    if (bitdepth == 8)
                        { trnsrgb = B_LITTLE32((((int32_t)filptr[1])<<16)+(((int32_t)filptr[3])<<8)+((int32_t)filptr[5])+0xff000000); }
                //else {} //WARNING: PNG docs say: MUST compare all 48 bits :(
                break;
            case 3:
                    for (i=min(leng,paleng)-1; i>=0; i--)
                        palcol[i] &= B_LITTLE32((((int32_t)filptr[i])<<24)|0xffffff);
                break;
            default:;
                unexpectedTransparency();
            }
        }
        else if (i == B_LITTLE32(0x54414449)) { break; }  //IDAT

        filptr = &filptr[leng+4]; //crc = B_BIG32(B_UNBUF32(&filptr[-4]));
    }
    return 0;
}

extern "C" int32_t AndroidKpPngPreset(int8_t kcoltype, int8_t bitdepth, int32_t xsiz,
    int32_t *xmn, int32_t *palcol, int32_t *pitch, uintptr_t scanlineCapacity)
{
    int32_t i;
    auto &xsizbpl = *pitch;
    switch (kcoltype)
    {
    case 4: xmn[0] = 1; xmn[1] = 0; break;
    case 2: xmn[0] = 1; xmn[1] = 2; xmn[2] = 0; break;
    case 6: xmn[0] = 1; xmn[1] = 2; xmn[2] = 3; xmn[3] = 0; break;
    default: xmn[0] = 0; break;
    }
    switch (bitdepth)
    {
    case 1: for (i=2; i<256; i++) palcol[i] = palcol[i&1]; break;
    case 2: for (i=4; i<256; i++) palcol[i] = palcol[i&3]; break;
    case 4: for (i=16; i<256; i++) palcol[i] = palcol[i&15]; break;
    }

    //coltype: bitdepth:  format:
    //  0     1,2,4,8,16  I
    //  2           8,16  RGB
    //  3     1,2,4,8     P
    //  4           8,16  IA
    //  6           8,16  RGBA
    xsizbpl = ((0x04021301>>(kcoltype<<2))&15)*xsiz;
    switch (bitdepth)
    {
    case 1: xsizbpl = ((xsizbpl+7)>>3); break;
    case 2: xsizbpl = ((xsizbpl+3)>>2); break;
    case 4: xsizbpl = ((xsizbpl+1)>>1); break;
    }
    //Tests to see if xsiz > allocated space in olinbuf
    //Note: xsizbpl gets re-written inside initpass()
    if ((xsizbpl+1)*sizeof(uint8_t) > scanlineCapacity) return -1;
    return 0;
}
