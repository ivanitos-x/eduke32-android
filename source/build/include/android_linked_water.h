#pragma once
#if defined(__ANDROID__) && defined(POLYMER)
#include <stdint.h>
constexpr int kPolymerLinkedWaterViews = 2;
void polymer_linkedViewSurfaceAlpha(int slot, int sectorIndex, bool floor, uint8_t alpha);
void polymer_linkedViewSurfaceOpaque(int slot, int sectorIndex, bool floor);
bool polymer_linkedViewBeginPortal(int slot, int16_t const *seeds, int seedCount);
void polymer_linkedWaterVisibility(int sectorIndex, int32_t x, int32_t y, int32_t z, int32_t angle, int32_t horizon,
                                   uint8_t const *surfaces, float *coverage);
#ifdef EDUKE_ANDROID_VOIDSW
constexpr int kPolymerMagicWalls = 8;
unsigned polymer_visibleMagicWalls(int source, int x, int y, int z, int32_t ang, int32_t horiz,
                                   int const *walls, int count);
bool polymer_beginMagicWall(int wallId, int16_t const *seed);
#endif
extern int32_t pr_linkedwater;
#endif
