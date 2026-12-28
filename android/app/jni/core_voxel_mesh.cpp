#include "voxel_mesh.h"
#include "voxel_mesh.inc"

static_assert(sizeof(vert_t) == 10 && alignof(vert_t) == 2 && sizeof(voxrect_t) == 40);

extern "C" void EDukeVoxelEmitMesh(voxrect_t const *quads, int32_t count, int32_t textureWidth,
                                  int32_t textureHeight, float *vertices, uint32_t *indices)
{
    voxelEmitMesh(quads, count, textureWidth, textureHeight, vertices, indices);
}
