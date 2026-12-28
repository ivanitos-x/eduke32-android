#pragma once

static void voxelEmitMesh(voxrect_t const *quads, int32_t count, int32_t textureWidth,
                         int32_t textureHeight, float *vertices, uint32_t *indices)
{
    const float phack[2] = { 0, 1.f / 256.f };
    const float ru = 1.f / ((float)textureWidth);
    const float rv = 1.f / ((float)textureHeight);

    for (int i = 0; i < count; ++i)
    {
        auto const vptr = &quads[i].v[0];
        // vec3_u16_t retains the original unsigned 16-bit midpoint sum.
        auto const vsum = vptr[0].xyz + vptr[2].xyz;

        for (int j = 0; j < 4; ++j)
        {
            float *const out = vertices + (i * 4 + j) * 5;
            out[0] = ((float)vptr[j].x) - phack[vsum.x>(vptr[j].x<<1)] + phack[vsum.x<(vptr[j].x<<1)];
            out[1] = ((float)vptr[j].y) - phack[vsum.y>(vptr[j].y<<1)] + phack[vsum.y<(vptr[j].y<<1)];
            out[2] = ((float)vptr[j].z) - phack[vsum.z>(vptr[j].z<<1)] + phack[vsum.z<(vptr[j].z<<1)];
            out[3] = ((float)vptr[j].u) * ru;
            out[4] = ((float)vptr[j].v) * rv;
        }

        uint32_t *const out = indices + i * 6;
        out[0] = i * 4;
        out[1] = i * 4 + 1;
        out[2] = i * 4 + 2;
        out[3] = i * 4;
        out[4] = i * 4 + 2;
        out[5] = i * 4 + 3;
    }
}
