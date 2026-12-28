#ifdef EDUKE_SHARED_VOXEL_FACES
#include "voxel_faces.h"
#else
#include "voxel_faces.inc"
#endif

static void enumerateVoxelFaces(VoxelFaceEnumeration &scan, VoxelFaceCallback emit)
{
#ifdef EDUKE_SHARED_VOXEL_FACES
    EDukeVoxelEnumerateFaces(&scan, emit);
#else
    voxelEnumerateFaces(scan, emit);
#endif
}
