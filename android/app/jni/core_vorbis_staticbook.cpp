#define OV_EXCLUDE_STATIC_CALLBACKS
#include "minivorbis.h"
#include "vorbis_codebook.h"
#include "vorbis_staticbook_api.h"
#include <stdlib.h>
#define VSB_PACK extern "C" int AndroidVorbis_StaticBookPack(const static_codebook *c,oggpack_buffer *opb,const VorbisStaticBookOps *ops)
#define VSB_UNPACK extern "C" static_codebook *AndroidVorbis_StaticBookUnpack(oggpack_buffer *opb,const VorbisStaticBookOps *ops)
#define VSB_WRITE ops->write
#define VSB_READ ops->read
#define VSB_BYTES ops->bytes
#define VSB_ILOG ops->ilog
#define VSB_QUANTVALS ops->quantvals
#define VSB_MALLOC ops->allocate
#define VSB_CALLOC ops->allocateZero
#define VSB_DESTROY ops->destroy
#include "vorbis_staticbook.inc"
