#pragma once
#include <stdint.h>

// All destinations are engine-owned arrays, filled once by the existing startup path.
// No shared lookup storage, caches, guard flag, diagnostic or renderer state.
extern "C" void AndroidInitSqrtTables(uint16_t *sqrtable, uint16_t *shlookup, uint16_t *sqrtable_old);
extern "C" void AndroidInitAngleTables(int16_t *sintable, int16_t *radarang, int32_t *qradarang);
extern "C" void AndroidInitBrightnessTable(char (*britable)[256]);
