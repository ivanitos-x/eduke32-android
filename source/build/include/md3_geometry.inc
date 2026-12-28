// Model geometry math from mdsprite.cpp. The caller supplies all storage.

static inline void  invertmatrix(const float *m, float *out)
{
    float det;

    det  = (m[0] * (m[4]*m[8] - m[5] * m[7]))
         - (m[1] * (m[3]*m[8] - m[5] * m[6]))
         + (m[2] * (m[3]*m[7] - m[4] * m[6]));

    if (det == 0.0f)
    {
        Bmemset(out, 0, sizeof(float) * 9);
        out[8] = out[4] = out[0] = 1.f;
        return;
    }

    det = 1.0f / det;

    out[0] = det * (m[4] * m[8] - m[5] * m[7]);
    out[1] = det * (m[2] * m[7] - m[1] * m[8]);
    out[2] = det * (m[1] * m[5] - m[2] * m[4]);
    out[3] = det * (m[5] * m[6] - m[3] * m[8]);
    out[4] = det * (m[0] * m[8] - m[2] * m[6]);
    out[5] = det * (m[2] * m[3] - m[0] * m[5]);
    out[6] = det * (m[3] * m[7] - m[1] * m[6]);
    out[7] = det * (m[1] * m[6] - m[0] * m[7]);
    out[8] = det * (m[0] * m[4] - m[1] * m[3]);
}

static inline void  normalize(float *vec)
{
    float norm;

    if ((norm = vec[0] * vec[0] + vec[1] * vec[1] + vec[2] * vec[2]) == 0.f)
        return;

    norm = 1.f / Bsqrtf(norm);
    vec[0] *= norm;
    vec[1] *= norm;
    vec[2] *= norm;
}
static bool md3BuildGeometry(const AndroidMD3Geometry &work
#ifdef MD3_GEOMETRY_DIAGNOSTICS
                             , const char *modelName
#endif
)
{
    int framei, verti, trii;
    float vec1[5], vec2[5], mat[9], r;

    verti = 0;
    while (verti < (work.frameCount * work.vertexCount))
    {
        md3xyzn_t const & xyzn = work.positions[verti];

        // normal extraction from packed spherical coordinates
        // FIXME: swapping lat and lng because of npherno's compiler
        uint8_t lat = xyzn.nlng;
        uint8_t lng = xyzn.nlat;
        size_t verti15 = (size_t)verti * 15;

        work.vertices[verti15 + 0] = xyzn.x;
        work.vertices[verti15 + 1] = xyzn.y;
        work.vertices[verti15 + 2] = xyzn.z;

        work.vertices[verti15 + 3] = work.cosine[lat] * work.sine[lng];
        work.vertices[verti15 + 4] = work.sine[lat] * work.sine[lng];
        work.vertices[verti15 + 5] = work.cosine[lng];

        ++verti;
    }

    uint32_t numverts = work.vertexCount;

    trii = 0;
    while (trii < work.triangleCount)
    {
        int32_t const * const i = work.triangles[trii].i;
        uint32_t const * const u = (uint32_t const *)i;

        // let the vertices know they're being referenced by a triangle
        if (u[0] >= numverts ||u[1] >= numverts || u[2] >= numverts)
        {
            // corrupt model
            return false;
        }
        work.triangleUses[u[0]]++;
        work.triangleUses[u[1]]++;
        work.triangleUses[u[2]]++;

        uint32_t const tris15[] = { u[0] * 15, u[1] * 15, u[2] * 15 };


        framei = 0;
        while (framei < work.frameCount)
        {
            const uint32_t verti15 = framei * work.vertexCount * 15;

            vec1[0] = work.vertices[verti15 + tris15[1]]     - work.vertices[verti15 + tris15[0]];
            vec1[1] = work.vertices[verti15 + tris15[1] + 1] - work.vertices[verti15 + tris15[0] + 1];
            vec1[2] = work.vertices[verti15 + tris15[1] + 2] - work.vertices[verti15 + tris15[0] + 2];
            vec1[3] = work.texcoords[u[1]].u - work.texcoords[u[0]].u;
            vec1[4] = work.texcoords[u[1]].v - work.texcoords[u[0]].v;

            vec2[0] = work.vertices[verti15 + tris15[2]]     - work.vertices[verti15 + tris15[1]];
            vec2[1] = work.vertices[verti15 + tris15[2] + 1] - work.vertices[verti15 + tris15[1] + 1];
            vec2[2] = work.vertices[verti15 + tris15[2] + 2] - work.vertices[verti15 + tris15[1] + 2];
            vec2[3] = work.texcoords[u[2]].u - work.texcoords[u[1]].u;
            vec2[4] = work.texcoords[u[2]].v - work.texcoords[u[1]].v;

            r = (vec1[3] * vec2[4] - vec2[3] * vec1[4]);
            if (r != 0.0f)
            {
                r = 1.f/r;

                // tangent
                mat[0] = (vec2[4] * vec1[0] - vec1[4] * vec2[0]) * r;
                mat[1] = (vec2[4] * vec1[1] - vec1[4] * vec2[1]) * r;
                mat[2] = (vec2[4] * vec1[2] - vec1[4] * vec2[2]) * r;

                normalize(&mat[0]);

                // bitangent
                mat[3] = (vec1[3] * vec2[0] - vec2[3] * vec1[0]) * r;
                mat[4] = (vec1[3] * vec2[1] - vec2[3] * vec1[1]) * r;
                mat[5] = (vec1[3] * vec2[2] - vec2[3] * vec1[2]) * r;

                normalize(&mat[3]);
            }
            else
                Bmemset(mat, 0, sizeof(float) * 6);

            // T and B are shared for the three vertices in that triangle
            size_t const offs = (framei * numverts * 15) + 6;
            size_t j = 0;
            do
            {
                size_t const offsi = offs + j;
                work.vertices[offsi + tris15[0]] += mat[j];
                work.vertices[offsi + tris15[1]] += mat[j];
                work.vertices[offsi + tris15[2]] += mat[j];
            }
            while (++j < 6);

            ++framei;
        }

        ++trii;
    }

    // now that we accumulated the TBNs, average and invert them for each vertex
    int verti_end = work.frameCount * work.vertexCount;

    verti = 0;
    while (verti < verti_end)
    {
        const int32_t curnumtris = work.triangleUses[verti % work.vertexCount];
        uint32_t const verti15 = verti * 15;

        if (curnumtris > 0)
        {
            const float rfcurnumtris = 1.f/(float)curnumtris;
            size_t i = 6;
            do
                work.vertices[i + verti15] *= rfcurnumtris;
            while (++i < 12);
        }
#ifdef MD3_GEOMETRY_DIAGNOSTICS
        else if (verti == verti%work.vertexCount)
        {
            OSD_Printf("%s: vert %d is unused\n", modelName, verti);
        }
#endif
        // copy N over
        Bmemcpy(&work.vertices[verti15 + 12], &work.vertices[verti15 + 3], sizeof(float) * 3);
        invertmatrix(&work.vertices[verti15 + 6], mat);
        Bmemcpy(&work.vertices[verti15 + 6], mat, sizeof(float) * 9);

        ++verti;
    }
    return true;
}
