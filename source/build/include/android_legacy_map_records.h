// Build v5/v6 map records. File handles and map arrays belong to each engine.
#pragma once

#include "build.h"

using LegacyMapRead = bool (*)(void *context, void *destination, size_t size);
struct sectortypev6;
struct walltypev6;
struct spritetypev6;
using LegacyMapSectorWriter = void (*)(sectortypev6 *, sectortype *);
using LegacyMapWallWriter = void (*)(walltypev6 *, walltype *);
using LegacyMapSpriteWriter = void (*)(spritetypev6 *, spritetype *);
using LegacyMapCheckSprite = void (*)(int index);

#ifndef LEGACY_MAP_RECORD_LINKAGE
#define LEGACY_MAP_RECORD_LINKAGE extern "C"
#define LEGACY_MAP_RECORD_DEFAULT_LINKAGE
#endif

LEGACY_MAP_RECORD_LINKAGE bool AndroidLegacyMapReadSectors(
    int version, sectortype *destination, int count, void *context, LegacyMapRead read,
    LegacyMapSectorWriter write);

LEGACY_MAP_RECORD_LINKAGE bool AndroidLegacyMapReadWalls(
    int version, walltype *destination, int count, const sectortype *sectors, int sectorCount,
    void *context, LegacyMapRead read, LegacyMapWallWriter write);

LEGACY_MAP_RECORD_LINKAGE bool AndroidLegacyMapReadSprites(
    int version, spritetype *destination, int count, const sectortype *sectors, void *context,
    LegacyMapRead read, LegacyMapSpriteWriter write, LegacyMapCheckSprite checkSprite);

#ifdef LEGACY_MAP_RECORD_DEFAULT_LINKAGE
#undef LEGACY_MAP_RECORD_LINKAGE
#undef LEGACY_MAP_RECORD_DEFAULT_LINKAGE
#endif
