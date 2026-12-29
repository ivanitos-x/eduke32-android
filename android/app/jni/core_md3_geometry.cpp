#include "android_md3_geometry.h"
#include "md3_geometry.inc"

static_assert(sizeof(md3xyzn_t) == 8 && sizeof(md3tri_t) == 12 && sizeof(md3uv_t) == 8);

extern "C" bool EDukeMD3BuildGeometry(const AndroidMD3Geometry *geometry)
{
    return md3BuildGeometry(*geometry);
}

static_assert(sizeof(md2tri_t) == 12 && sizeof(md2uv_t) == 4 &&
              sizeof(md2vert_t) == 4 && offsetof(md2frame_t, verts) == 40);

extern "C" void EDukeMD2ConvertGeometry(const AndroidMD2Geometry *geometry)
{
    const AndroidMD2Geometry &g = *geometry;
    for (int32_t i = 0; i < g.triangleCount; ++i)
    {
        for (int32_t j = 0; j < 3; ++j)
        {
            g.outTriangles[i].i[j] = i*3 + j;
            g.outTexcoords[i*3+j].u = (float)(g.texcoords[g.triangles[i].u[j]].u) / (float)(g.skinWidth);
            g.outTexcoords[i*3+j].v = (float)(g.texcoords[g.triangles[i].u[j]].v) / (float)(g.skinHeight);

            for (int32_t k = 0; k < g.frameCount; ++k)
            {
                const md2frame_t *f = (const md2frame_t *)&g.frames[k*g.frameBytes];
                g.outPositions[(k*g.vertexCount) + (i*3) + j].x = (int16_t) (((f->verts[g.triangles[i].v[j]].v[0] * f->mul.x) + f->add.x) * 64.f);
                g.outPositions[(k*g.vertexCount) + (i*3) + j].y = (int16_t) (((f->verts[g.triangles[i].v[j]].v[1] * f->mul.y) + f->add.y) * 64.f);
                g.outPositions[(k*g.vertexCount) + (i*3) + j].z = (int16_t) (((f->verts[g.triangles[i].v[j]].v[2] * f->mul.z) + f->add.z) * 64.f);
            }
        }
    }
}
