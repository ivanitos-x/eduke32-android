// Included only by the Android Polymer translation unit. Preserve each historic
// exported C++ entry point and each client's default allocator ownership.
#include "android_tess.h"
static void *androidTessAlloc(void *,unsigned int size) { return _xmalloc(size); }
static void *androidTessRealloc(void *,void *ptr,unsigned int size) { return _xrealloc(ptr,size); }
static void androidTessFree(void *,void *ptr) { _xfree(ptr); }
static TESSalloc androidTessDefault = {androidTessAlloc,androidTessRealloc,androidTessFree,0,0,0,0,0,0,0};
TESStesselator *tessNewTess(TESSalloc *alloc) { return AndroidTess_new(alloc ? alloc : &androidTessDefault); }
void tessDeleteTess(TESStesselator *tess) { AndroidTess_delete(tess); }
void tessAddContour(TESStesselator *tess,int size,const void *pointer,int stride,int count) { AndroidTess_addContour(tess,size,pointer,stride,count); }
void tessSetOption(TESStesselator *tess,int option,int value) { AndroidTess_setOption(tess,option,value); }
int tessTesselate(TESStesselator *tess,int windingRule,int elementType,int polySize,int vertexSize,const GLfloat *normal) { return AndroidTess_tesselate(tess,windingRule,elementType,polySize,vertexSize,normal); }
inline int tessGetVertexCount(const TESStesselator *tess) { return AndroidTess_vertexCount(tess); }
inline const GLfloat *tessGetVertices(const TESStesselator *tess) { return AndroidTess_vertices(tess); }
inline const TESSindex *tessGetVertexIndices(const TESStesselator *tess) { return AndroidTess_vertexIndices(tess); }
inline int tessGetElementCount(const TESStesselator *tess) { return AndroidTess_elementCount(tess); }
inline const TESSindex *tessGetElements(const TESStesselator *tess) { return AndroidTess_elements(tess); }
BucketAlloc *createBucketAlloc(TESSalloc *alloc,unsigned int itemSize,unsigned int bucketSize) { return AndroidTess_createBucketAlloc(alloc,itemSize,bucketSize); }
TESSmesh *tessMeshUnion(TESSalloc *alloc,TESSmesh *mesh1,TESSmesh *mesh2) { return AndroidTess_meshUnion(alloc,mesh1,mesh2); }
