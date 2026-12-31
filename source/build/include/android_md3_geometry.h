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

// Validate signed legacy count/stride products before allocation and reject
// triangle indices outside the caller's loaded position and UV arrays.
// A negative fileLength means that the VFS could not supply the size; the
// caller's existing exact-length read checks still apply.
extern "C" bool EDukeMD2ValidateHeader(const md2head_t *header, int64_t fileLength);
extern "C" bool EDukeMD2ValidateIndices(const md2tri_t *triangles, int32_t triangleCount,
                                        int32_t positionCount, int32_t texcoordCount);

// MD3 file layout plans are arithmetic only; the client owns every seek,
// read, allocation and model/GL lifetime. Negative fileLength is unknown.
struct AndroidMD3HeaderPlan
{
    int32_t frameBytes, tagBytes;
};
struct AndroidMD3SurfacePlan
{
    int32_t offsets[4], lengths[4], totalBytes, nextOffset;
};
extern "C" bool EDukeMD3PlanHeader(const md3head_t *header, int64_t fileLength,
                                    AndroidMD3HeaderPlan *plan);
extern "C" bool EDukeMD3PlanSurface(const md3head_t *header, const md3surf_t *surface,
                                     int32_t surfaceOffset, bool hasNext, int64_t fileLength,
                                     AndroidMD3SurfacePlan *plan);
extern "C" bool EDukeMD3ValidateIndices(const md3tri_t *triangles, int32_t triangleCount,
                                        int32_t vertexCount);
