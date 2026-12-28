#ifndef EDUKE_VOXEL_FACES_H
#define EDUKE_VOXEL_FACES_H

#include <stdint.h>

struct VoxelFaceEnumeration
{
    int32_t const *occupied;
    int32_t sizeX, sizeY, sizeZ, yzSize;
    // Both arrays hold max(sizeY, sizeZ) + 1 entries.
    int32_t *runStarts, *runBoundaries;
    int32_t lastBoundary;
};

using VoxelFaceCallback = void (*)(int32_t, int32_t, int32_t, int32_t, int32_t,
                                  int32_t, int32_t, int32_t, int32_t, int32_t);

extern "C" void EDukeVoxelEnumerateFaces(VoxelFaceEnumeration *scan, VoxelFaceCallback emit);

#endif
