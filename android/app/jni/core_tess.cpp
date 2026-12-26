// Compile original libtess2 implementation once, retaining its exact algorithm.
#include "android_tess.h"
using GLfloat = float;
#define LIBTESS2_IMPLEMENTATION
#define LIBTESS2_CORE_IMPLEMENTATION
#define tessNewTess AndroidTess_new
#define tessDeleteTess AndroidTess_delete
#define tessAddContour AndroidTess_addContour
#define tessSetOption AndroidTess_setOption
#define tessTesselate AndroidTess_tesselate
#define tessGetVertexCount AndroidTess_vertexCount
#define tessGetVertices AndroidTess_vertices
#define tessGetVertexIndices AndroidTess_vertexIndices
#define tessGetElementCount AndroidTess_elementCount
#define tessGetElements AndroidTess_elements
#define createBucketAlloc AndroidTess_createBucketAlloc
#define tessMeshUnion AndroidTess_meshUnion
#include "libtess2.h"
