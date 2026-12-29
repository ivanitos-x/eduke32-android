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

extern "C" bool EDukeMD2ValidateHeader(const md2head_t *header, int64_t fileLength)
{
    if (!header) return false;
    auto const &h = *header;
    if (h.numskins < 0 || h.numverts < 0 || h.numuv < 0 || h.numtris < 0 ||
        h.numglcmds < 0 || h.numframes < 0 || h.framebytes < 0)
        return false;

    // These byte counts are passed to the existing signed kread interface.
    int64_t const frames = int64_t(h.numframes) * h.framebytes;
    int64_t const skins = int64_t(h.numskins) * 64;
    int64_t const commands = int64_t(h.numglcmds) * sizeof(int32_t);
    int64_t const triangles = int64_t(h.numtris) * sizeof(md2tri_t);
    int64_t const texcoords = int64_t(h.numuv) * sizeof(md2uv_t);
    if (frames > INT32_MAX || skins > INT32_MAX || commands > INT32_MAX ||
        triangles > INT32_MAX || texcoords > INT32_MAX)
        return false;

    // Every declared vertex must fit in each frame. Frame padding is allowed.
    if (h.numframes && int64_t(offsetof(md2frame_t, verts)) +
                       int64_t(h.numverts) * sizeof(md2vert_t) > h.framebytes)
        return false;

    // Preserve signed products used by the downstream MD3 converter/indexing.
    int64_t const convertedVerts = int64_t(h.numtris) * 3;
    int64_t const convertedPositions = convertedVerts * h.numframes;
    if (convertedVerts > INT32_MAX || convertedPositions > INT32_MAX ||
        int64_t(h.numframes) * 2 > INT32_MAX)
        return false;
    if (uint64_t(convertedPositions) > SIZE_MAX / sizeof(md3xyzn_t) ||
        uint64_t(convertedVerts) > SIZE_MAX / sizeof(md3uv_t) ||
        uint64_t(h.numframes) > SIZE_MAX / sizeof(md3frame_t) ||
        uint64_t(h.numframes) * 2 > SIZE_MAX / sizeof(vec3f_t) ||
        uint64_t(h.numskins) > SIZE_MAX / (sizeof(GLuint) * HICTINT_MEMORY_COMBINATIONS))
        return false;

    // Zero-length sections keep legacy ignored offsets. Do not require EOF
    // equality, section ordering, or a particular padding/alignment convention.
    auto const fits = [fileLength](int32_t offset, int64_t bytes) {
        return !bytes || (offset >= 0 && (fileLength < 0 || int64_t(offset) + bytes <= fileLength));
    };
    return fits(h.ofsframes, frames) && fits(h.ofsskins, skins) && fits(h.ofsglcmds, commands) &&
           fits(h.ofstris, triangles) && fits(h.ofsuv, texcoords);
}

extern "C" bool EDukeMD2ValidateIndices(const md2tri_t *triangles, int32_t triangleCount,
                                        int32_t positionCount, int32_t texcoordCount)
{
    if (triangleCount < 0 || positionCount < 0 || texcoordCount < 0 || (!triangles && triangleCount))
        return false;
    for (int32_t i = 0; i < triangleCount; ++i)
        for (int j = 0; j < 3; ++j)
            if (triangles[i].v[j] >= positionCount || triangles[i].u[j] >= texcoordCount)
                return false;
    return true;
}
