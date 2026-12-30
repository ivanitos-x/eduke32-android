#pragma once

// Codebook layout and bit order from minivorbis.h (Xiph.Org BSD license).
// The surrounding codec supplies ogg_uint32_t.

typedef struct static_codebook{
  long   dim;           /* codebook dimensions (elements per vector) */
  long   entries;       /* codebook entries */
  char  *lengthlist;    /* codeword lengths in bits */

  /* mapping ***************************************************************/
  int    maptype;       /* 0=none
                           1=implicitly populated values from map column
                           2=listed arbitrary values */

  /* The below does a linear, single monotonic sequence mapping. */
  long     q_min;       /* packed 32 bit float; quant value 0 maps to minval */
  long     q_delta;     /* packed 32 bit float; val 1 - val 0 == delta */
  int      q_quant;     /* bits: 0 < quant <= 16 */
  int      q_sequencep; /* bitflag */

  long     *quantlist;  /* map == 1: (int)(entries^(1/dim)) element column map
                           map == 2: list of dim*entries quantized entry vals
                        */
  int allocedp;
} static_codebook;

typedef struct codebook{
  long dim;           /* codebook dimensions (elements per vector) */
  long entries;       /* codebook entries */
  long used_entries;  /* populated codebook entries */
  const static_codebook *c;

  /* for encode, the below are entry-ordered, fully populated */
  /* for decode, the below are ordered by _bitreversed codeword and only
     used entries are populated */
  float        *valuelist;  /* list of dim*entries actual entry values */
  ogg_uint32_t *codelist;   /* list of bitstream codewords for each entry */

  int          *dec_index;  /* only used if sparseness collapsed */
  char         *dec_codelengths;
  ogg_uint32_t *dec_firsttable;
  int           dec_firsttablen;
  int           dec_maxlength;

  /* The current encoder uses only centered, integer-only lattice books. */
  int           quantvals;
  int           minval;
  int           delta;
} codebook;

static inline ogg_uint32_t bitreverse(ogg_uint32_t x){
  x=    ((x>>16)&0x0000ffffUL) | ((x<<16)&0xffff0000UL);
  x=    ((x>> 8)&0x00ff00ffUL) | ((x<< 8)&0xff00ff00UL);
  x=    ((x>> 4)&0x0f0f0f0fUL) | ((x<< 4)&0xf0f0f0f0UL);
  x=    ((x>> 2)&0x33333333UL) | ((x<< 2)&0xccccccccUL);
  return((x>> 1)&0x55555555UL) | ((x<< 1)&0xaaaaaaaaUL);
}

#ifdef __cplusplus
extern "C" {
#endif

void AndroidVorbis_SortDecodeWords(ogg_uint32_t *,ogg_uint32_t **,int);
void AndroidVorbis_BuildDecodeOrder(ogg_uint32_t *,ogg_uint32_t **,int,int *,ogg_uint32_t *);
int AndroidVorbis_BuildDecodeIndex(const static_codebook *,const int *,int *);
int AndroidVorbis_BuildDecodeLengths(const static_codebook *,const int *,char *,int *);
int AndroidVorbis_MakeWords(const char *lengths,long count,long sparsecount,ogg_uint32_t *words);
void AndroidVorbis_ExpandBook(const static_codebook *book,int quantvals,float minimum,float delta,
                             const int *sparsemap,float *values);
void AndroidVorbis_FillDecodeTable(codebook *book,int entries,int tableSize);

#ifdef __cplusplus
}
#endif
