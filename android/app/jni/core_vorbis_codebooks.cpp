#include <math.h>
#include <stdint.h>
#include <string.h>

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
