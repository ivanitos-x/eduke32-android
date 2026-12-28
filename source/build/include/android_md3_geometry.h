#pragma once

#include "build.h"
#include "mdsprite.h"

struct AndroidMD3Geometry
{
    const md3xyzn_t *positions;
    const md3tri_t *triangles;
    const md3uv_t *texcoords;
    const float *cosine;
    const float *sine;
    float *vertices;
    int32_t *triangleUses;
    int32_t vertexCount;
    int32_t triangleCount;
    int32_t frameCount;
};

// The caller supplies zeroed tangent storage and triangle counts.
extern "C" bool EDukeMD3BuildGeometry(const AndroidMD3Geometry *geometry);
