#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "vorbis_floor_api.h"

// Match minivorbis rounding on the Windows host harness.
#if defined(_WIN32) && !defined(__SYMBIAN32__)
#define rint(x) (floor((x)+0.5f))
#endif
#include "vorbis_floor_point.inc"
#include "vorbis_floor_fit.inc"

int *AndroidVorbis_FloorFit(void *block, VorbisFloorAlloc alloc, VorbisFloorError fail,
                            vorbis_look_floor1 *look,
                            const float *mdct, const float *mask)
{
    return vorbisFloorFit(block, alloc, fail, look, mdct, mask);
}

int *AndroidVorbis_FloorInterpolate(void *block, VorbisFloorAlloc alloc, vorbis_look_floor1 *look,
                                    int *a, int *b, int delta)
{
    return vorbisFloorInterpolate(block, alloc, look, a, b, delta);
}

#include "vorbis_floor_prepare.inc"

void AndroidVorbis_FloorPrepare(vorbis_look_floor1 *look, vorbis_info_floor1 *info)
{
    vorbisFloorPrepare(look, info);
}
