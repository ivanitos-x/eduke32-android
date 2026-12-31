#pragma once

#include <stdint.h>

// Cold post-copy step for an appended clipmap. The caller owns the native
// record types and bounds checks; this never touches existing map records.
namespace ClipMapRebase
{
struct Bases
{
    int32_t sector, wall;
};

template <class Sector, class Wall, class Sprite>
static inline void appended(Sector *sectors, int32_t sectorCount,
                           Wall *walls, int32_t wallCount,
                           Sprite *sprites, int32_t spriteCount, Bases base)
{
    for (int32_t i = 0; i < sectorCount; ++i)
        sectors[i].wallptr += base.wall;
    for (int32_t i = 0; i < wallCount; ++i)
    {
        if (walls[i].point2 >= 0)
            walls[i].point2 += base.wall;
        if (walls[i].nextwall >= 0)
        {
            walls[i].nextwall += base.wall;
            walls[i].nextsector += base.sector;
        }
    }
    for (int32_t i = 0; i < spriteCount; ++i)
        if (sprites[i].sectnum >= 0)
            sprites[i].sectnum += base.sector;
}
}
