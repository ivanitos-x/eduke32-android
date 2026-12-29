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

// A legacy MD2 triangle has separate position and texture indices. Expand its
// corners into MD3 vertices, without touching loader memory or frame metadata.
// Every input/output array and the frame stride are owned by the caller.
struct AndroidMD2Geometry
{
    const char *frames;
    const md2tri_t *triangles;
    const md2uv_t *texcoords;
    md3tri_t *outTriangles;
    md3uv_t *outTexcoords;
    md3xyzn_t *outPositions;
    int32_t frameBytes;
    int32_t frameCount;
    int32_t triangleCount;
    int32_t vertexCount; // triangleCount*3, as allocated by the MD2 loader
    int32_t skinWidth;
    int32_t skinHeight;
};

extern "C" void EDukeMD2ConvertGeometry(const AndroidMD2Geometry *geometry);
