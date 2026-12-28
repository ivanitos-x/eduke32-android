#ifdef EDUKE_SHARED_VOXEL_MESH
#include "voxel_mesh.h"
#else
#include "voxel_mesh.inc"
#endif

static void emitVoxelMesh(voxrect_t const *quads, voxmodel_t *model)
{
#ifdef EDUKE_SHARED_VOXEL_MESH
    EDukeVoxelEmitMesh(quads, model->qcnt, model->mytexx, model->mytexy, model->vertex, model->index);
#else
    voxelEmitMesh(quads, model->qcnt, model->mytexx, model->mytexy, model->vertex, model->index);
#endif
}
