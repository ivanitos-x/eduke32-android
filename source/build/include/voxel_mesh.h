#pragma once

#include "build.h"
#include "mdsprite.h"

// Write 20 vertex components and six indices per quad into caller-owned buffers.
extern "C" void EDukeVoxelEmitMesh(voxrect_t const *quads, int32_t count, int32_t textureWidth,
                                  int32_t textureHeight, float *vertices, uint32_t *indices);
