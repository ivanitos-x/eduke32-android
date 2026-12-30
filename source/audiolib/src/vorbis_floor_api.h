#pragma once
#include "vorbis_floor_types.h"

// Synchronous only. The client owns the block, lookup, inputs and result.
typedef void *(*VorbisFloorAlloc)(void *block, long bytes);
typedef void (*VorbisFloorError)(int code);

#ifdef __cplusplus
extern "C" {
#endif
void AndroidVorbis_FloorPrepare(vorbis_look_floor1 *, vorbis_info_floor1 *);
int *AndroidVorbis_FloorFit(void *, VorbisFloorAlloc, VorbisFloorError, vorbis_look_floor1 *,
                            const float *mdct, const float *mask);
int *AndroidVorbis_FloorInterpolate(void *, VorbisFloorAlloc, vorbis_look_floor1 *,
                                    int *a, int *b, int delta);
#ifdef __cplusplus
}
#endif
