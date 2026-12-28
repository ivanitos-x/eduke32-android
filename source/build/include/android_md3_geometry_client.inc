#include "android_md3_geometry.h"

#if !defined(EDUKE_SHARED_MD3_GEOMETRY) || defined(DEBUG_MODEL_MEM)
#ifdef DEBUG_MODEL_MEM
#define MD3_GEOMETRY_DIAGNOSTICS
#endif
#include "md3_geometry.inc"
#undef MD3_GEOMETRY_DIAGNOSTICS
#endif

static bool buildMD3SurfaceGeometry(const md3surf_t &surface, int32_t frames, int32_t *triangleUses,
                                    const float *cosine, const float *sine, const char *modelName)
{
    const AndroidMD3Geometry geometry{surface.xyzn, surface.tris, surface.uv, cosine, sine,
                                     surface.geometry, triangleUses, surface.numverts, surface.numtris, frames};
#ifdef DEBUG_MODEL_MEM
    return md3BuildGeometry(geometry, modelName);
#else
    UNREFERENCED_PARAMETER(modelName);
#ifdef EDUKE_SHARED_MD3_GEOMETRY
    return EDukeMD3BuildGeometry(&geometry);
#else
    return md3BuildGeometry(geometry);
#endif
#endif
}
