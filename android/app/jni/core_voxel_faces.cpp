#include "voxel_faces.inc"

extern "C" void EDukeVoxelEnumerateFaces(VoxelFaceEnumeration *scan, VoxelFaceCallback emit)
{
    voxelEnumerateFaces(*scan, emit);
}
