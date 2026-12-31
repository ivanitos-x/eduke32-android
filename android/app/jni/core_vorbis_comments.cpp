#define OV_EXCLUDE_STATIC_CALLBACKS
#include "minivorbis.h"
#include "vorbis_comments_api.h"
#include <string.h>
#define VC_FN(name) AndroidVorbisComment_##name
#define VC_PARAMS ,const VorbisCommentOps *ops
#define VC_ARGS ,ops
#define VC_UNPACK_SCOPE
#define VC_MALLOC ops->allocate
#define VC_REALLOC ops->resize
#define VC_CALLOC ops->allocateZero
#define VC_FREE ops->release
#define VC_READ ops->read
#define VC_BYTES ops->bytes
#define VC_READSTRING ops->readString
#include "vorbis_comments.inc"
