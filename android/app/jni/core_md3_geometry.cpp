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

static_assert(sizeof(md3frame_t) == 56 && sizeof(md3tag_t) == 112 &&
              sizeof(md3shader_t) == 68 && SIZEOF_MD3SURF_T == 108 &&
              SIZEOF_MD3HEAD_T == offsetof(md3head_t, frames));

static bool md3ReadFits(int64_t offset, int64_t bytes, int64_t fileLength)
{
    // Retain zero-byte seek/read behavior; those offsets are ignored by the
    // original loader. All arithmetic still has to fit the signed VFS API.
    if (offset < INT32_MIN || offset > INT32_MAX || bytes < 0 || bytes > INT32_MAX)
        return false;
    return !bytes || (offset >= 0 && offset + bytes <= INT32_MAX &&
                      (fileLength < 0 || offset + bytes <= fileLength));
}

extern "C" bool EDukeMD3PlanHeader(const md3head_t *header, int64_t fileLength,
                                    AndroidMD3HeaderPlan *plan)
{
    if (!header || !plan) return false;
    auto const &h = *header;
    // Both loaders/renderers require a surface and a frame. Tags are read
    // exactly as before (numtags, not numtags * numframes).
    if (h.numframes <= 0 || h.numsurfs <= 0 || h.numtags < 0)
        return false;
    int64_t const frames = int64_t(h.numframes) * int64_t(sizeof(md3frame_t));
    int64_t const tags = int64_t(h.numtags) * int64_t(sizeof(md3tag_t));
    if (!md3ReadFits(h.ofsframes, frames, fileLength) ||
        !md3ReadFits(h.ofstags, tags, fileLength) ||
        !md3ReadFits(h.ofssurfs, SIZEOF_MD3SURF_T, fileLength) ||
        uint64_t(h.numsurfs) > SIZE_MAX / int64_t(sizeof(md3surf_t)) ||
        int64_t(h.numsurfs) * int64_t(sizeof(md3surf_t)) > INT32_MAX ||
        (fileLength >= 0 && int64_t(h.numsurfs) * SIZEOF_MD3SURF_T > fileLength))
        return false;
    *plan = {int32_t(frames), int32_t(tags)};
    return true;
}

extern "C" bool EDukeMD3PlanSurface(const md3head_t *header, const md3surf_t *surface,
                                     int32_t surfaceOffset, bool hasNext, int64_t fileLength,
                                     AndroidMD3SurfacePlan *plan)
{
    if (!header || !surface || !plan || header->numframes <= 0) return false;
    auto const &s = *surface;
    if (s.numframes < 0 || s.numverts < 0 || s.numtris < 0 || s.numshaders < 0 ||
        (s.numverts && s.numframes < header->numframes))
        return false;
    // Downstream Polymer's geometry allocation has a signed element product.
    int64_t const framesVerts = int64_t(s.numverts) * header->numframes;
    if (framesVerts > INT32_MAX / 15 || uint64_t(framesVerts) > SIZE_MAX / (15 * sizeof(float)))
        return false;
    int64_t const verts = int64_t(s.numverts) * s.numframes;
    if (verts > INT32_MAX / int64_t(sizeof(md3xyzn_t)))
        return false;
    int64_t const offsets[] = {int64_t(surfaceOffset) + s.ofstris, int64_t(surfaceOffset) + s.ofsshaders,
                               int64_t(surfaceOffset) + s.ofsuv, int64_t(surfaceOffset) + s.ofsxyzn};
    int64_t const lengths[] = {int64_t(s.numtris) * int64_t(sizeof(md3tri_t)), int64_t(s.numshaders) * int64_t(sizeof(md3shader_t)),
                               int64_t(s.numverts) * int64_t(sizeof(md3uv_t)), verts * int64_t(sizeof(md3xyzn_t))};
    int64_t total = 0;
    AndroidMD3SurfacePlan result{};
    for (int i = 0; i < 4; ++i)
    {
        if (!md3ReadFits(offsets[i], lengths[i], fileLength)) return false;
        total += lengths[i];
        result.offsets[i] = int32_t(offsets[i]);
        result.lengths[i] = int32_t(lengths[i]);
    }
    int64_t const next = int64_t(surfaceOffset) + s.ofsend;
    if (total > INT32_MAX || uint64_t(total) > SIZE_MAX ||
        next < INT32_MIN || next > INT32_MAX ||
        (hasNext && !md3ReadFits(next, SIZEOF_MD3SURF_T, fileLength)))
        return false;
    result.totalBytes = int32_t(total);
    result.nextOffset = int32_t(next);
    *plan = result;
    return true;
}

extern "C" bool EDukeMD3ValidateIndices(const md3tri_t *triangles, int32_t triangleCount,
                                        int32_t vertexCount)
{
    if (triangleCount < 0 || vertexCount < 0 || (!triangles && triangleCount))
        return false;
    for (int32_t i = 0; i < triangleCount; ++i)
        for (int j = 0; j < 3; ++j)
            if (uint32_t(triangles[i].i[j]) >= uint32_t(vertexCount))
                return false;
    return true;
}
