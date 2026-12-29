// Preserve all JPEG tables, coefficient buffers and stream cursor in this client.
#include "android_kplib_jpeg.h"
static void initkpeg()
{
    AndroidKpJpegInitTables(unzig,zigit,dcflagor,colclip,colclipup8,colclipup16,crmul,cbmul,dct);
}
static void huffgetval(int32_t index,int32_t curbits,int32_t num,int32_t *daval,int32_t *dabits)
{
    AndroidKpJpegHuffmanValue(hufmaxatbit[index],hufvalatbit[index],huftable[index],curbits,num,daval,dabits);
}
static void jpegBuildHuffman(int32_t index,const uint8_t *&cursor,int32_t &length)
{
    const int32_t used=AndroidKpJpegBuildHuffman(cursor,hufnumatbit[index],hufmaxatbit[index],hufvalatbit[index],
        huftable[index],hufquickval[index],hufquickbits[index],&hufcnt[index],&hufquickcnt[index]);
    cursor+=used;
    length-=used;
}
static void jpegPrepareQuant(int32_t index,int32_t prec,const uint8_t *&cursor)
{
    AndroidKpJpegPrepareQuant(cursor,prec,unzig,cosqr16,quantab[index]);
    cursor+=prec ? 128 : 64;
}
