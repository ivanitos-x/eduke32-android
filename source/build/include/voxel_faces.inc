// CPU-only face scan. Geometry emission and scratch storage stay with the caller.
#include "voxel_faces.h"

#include <string.h>

static void voxelEnumerateFaces(VoxelFaceEnumeration &scan, VoxelFaceCallback daquad)
{
    struct { int32_t x, y, z; } const voxsiz{scan.sizeX, scan.sizeY, scan.sizeZ};
    auto const isolid = [&scan, &voxsiz](int32_t x, int32_t y, int32_t z)
    {
        if (((uint32_t)x >= (uint32_t)voxsiz.x) | ((uint32_t)y >= (uint32_t)voxsiz.y) | ((uint32_t)z >= (uint32_t)voxsiz.z))
            return false;

        z += x*scan.yzSize + y*voxsiz.z;
        return (uint32_t(scan.occupied[z >> 5]) & (1u << (z & 31))) != 0;
    };

    auto const bx0 = scan.runStarts;
    auto const by0 = scan.runBoundaries;
    auto &oz = scan.lastBoundary;
    int32_t ov;
    int32_t i;
    int32_t const maxRows = voxsiz.y > voxsiz.z ? voxsiz.y : voxsiz.z;
    memset(by0, -1, (maxRows + 1) * sizeof(*by0));
    int32_t v = 0;

    for (i=-1; i<=1; i+=2)
        for (int y=0; y<voxsiz.y; y++)
            for (int x=0; x<=voxsiz.x; x++)
                for (int z=0; z<=voxsiz.z; z++)
                {
                    ov = v; v = (isolid(x, y, z) && (!isolid(x, y+i, z)));
                    if ((by0[z] >= 0) && ((by0[z] != oz) || (v >= ov)))
                    {
                        daquad(bx0[z], y, by0[z], x, y, by0[z], x, y, z, i>=0);
                        by0[z] = -1;
                    }

                    if (v > ov) oz = z;
                    else if ((v < ov) && (by0[z] != oz)) { bx0[z] = x; by0[z] = oz; }
                }

    for (i=-1; i<=1; i+=2)
        for (int z=0; z<voxsiz.z; z++)
            for (int x=0; x<=voxsiz.x; x++)
                for (int y=0; y<=voxsiz.y; y++)
                {
                    ov = v; v = (isolid(x, y, z) && (!isolid(x, y, z-i)));
                    if ((by0[y] >= 0) && ((by0[y] != oz) || (v >= ov)))
                    {
                        daquad(bx0[y], by0[y], z, x, by0[y], z, x, y, z, (i>=0)+2);
                        by0[y] = -1;
                    }

                    if (v > ov) oz = y;
                    else if ((v < ov) && (by0[y] != oz)) { bx0[y] = x; by0[y] = oz; }
                }

    for (i=-1; i<=1; i+=2)
        for (int x=0; x<voxsiz.x; x++)
            for (int y=0; y<=voxsiz.y; y++)
                for (int z=0; z<=voxsiz.z; z++)
                {
                    ov = v; v = (isolid(x, y, z) && (!isolid(x-i, y, z)));
                    if ((by0[z] >= 0) && ((by0[z] != oz) || (v >= ov)))
                    {
                        daquad(x, bx0[z], by0[z], x, y, by0[z], x, y, z, (i>=0)+4);
                        by0[z] = -1;
                    }

                    if (v > ov) oz = z;
                    else if ((v < ov) && (by0[z] != oz)) { bx0[z] = y; by0[z] = oz; }
                }
}
