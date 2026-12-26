#pragma once
// Android-only C ABI. A tessellator remains opaque and owns the allocator
// copied from its creating client; result buffers remain valid per libtess2.
struct TESStesselator;
struct TESSalloc;
struct TESSmesh;
struct BucketAlloc;
#ifdef __cplusplus
extern "C" {
#endif
#if defined(__GNUC__) || defined(__clang__)
# define EDUKE_TESS_EXPORT __attribute__((visibility("default")))
#else
# define EDUKE_TESS_EXPORT
#endif
EDUKE_TESS_EXPORT TESStesselator *AndroidTess_new(TESSalloc *alloc);
EDUKE_TESS_EXPORT void AndroidTess_delete(TESStesselator *tess);
EDUKE_TESS_EXPORT void AndroidTess_addContour(TESStesselator *tess,int size,const void *pointer,int stride,int count);
EDUKE_TESS_EXPORT void AndroidTess_setOption(TESStesselator *tess,int option,int value);
EDUKE_TESS_EXPORT int AndroidTess_tesselate(TESStesselator *tess,int windingRule,int elementType,int polySize,int vertexSize,const float *normal);
EDUKE_TESS_EXPORT int AndroidTess_vertexCount(const TESStesselator *tess);
EDUKE_TESS_EXPORT const float *AndroidTess_vertices(const TESStesselator *tess);
EDUKE_TESS_EXPORT const int *AndroidTess_vertexIndices(const TESStesselator *tess);
EDUKE_TESS_EXPORT int AndroidTess_elementCount(const TESStesselator *tess);
EDUKE_TESS_EXPORT const int *AndroidTess_elements(const TESStesselator *tess);
EDUKE_TESS_EXPORT BucketAlloc *AndroidTess_createBucketAlloc(TESSalloc *alloc,unsigned int itemSize,unsigned int bucketSize);
EDUKE_TESS_EXPORT TESSmesh *AndroidTess_meshUnion(TESSalloc *alloc,TESSmesh *mesh1,TESSmesh *mesh2);
#undef EDUKE_TESS_EXPORT
#ifdef __cplusplus
}
#endif
