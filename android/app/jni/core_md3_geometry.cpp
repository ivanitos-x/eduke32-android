#include "android_md3_geometry.h"
#include "md3_geometry.inc"

static_assert(sizeof(md3xyzn_t) == 8 && sizeof(md3tri_t) == 12 && sizeof(md3uv_t) == 8);

extern "C" bool EDukeMD3BuildGeometry(const AndroidMD3Geometry *geometry)
{
    return md3BuildGeometry(*geometry);
}
