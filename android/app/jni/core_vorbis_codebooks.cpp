#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

using ogg_uint32_t = uint32_t;
#include "vorbis_codebook.h"
#include "vorbis_codebook_kernels.inc"

extern "C" int AndroidVorbis_MakeWords(const char *lengths, long count, long sparsecount, ogg_uint32_t *words)
{
    return vorbisMakeWords(lengths, count, sparsecount, words);
}

extern "C" void AndroidVorbis_ExpandBook(const static_codebook *book, int quantvals, float minimum, float delta,
                                         const int *sparsemap, float *values)
{
    vorbisExpandBook(book, quantvals, minimum, delta, sparsemap, values);
}

extern "C" void AndroidVorbis_FillDecodeTable(codebook *book, int entries, int tableSize)
{
    vorbisFillDecodeTable(book, entries, tableSize);
}

extern "C" void AndroidVorbis_SortDecodeWords(ogg_uint32_t *codes,ogg_uint32_t **codep,int n)
{
    vorbisSortDecodeWords(codes,codep,n);
}

extern "C" void AndroidVorbis_BuildDecodeOrder(ogg_uint32_t *codes,ogg_uint32_t **codep,int n,int *sortindex,ogg_uint32_t *codelist)
{
    vorbisBuildDecodeOrder(codes,codep,n,sortindex,codelist);
}

extern "C" int AndroidVorbis_BuildDecodeIndex(const static_codebook *book,const int *sortindex,int *index)
{
    return vorbisBuildDecodeIndex(book,sortindex,index);
}

extern "C" int AndroidVorbis_BuildDecodeLengths(const static_codebook *book,const int *sortindex,char *lengths,int *maxLength)
{
    return vorbisBuildDecodeLengths(book,sortindex,lengths,maxLength);
}
