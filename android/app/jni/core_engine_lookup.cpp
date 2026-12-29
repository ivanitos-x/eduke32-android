// Build table math extracted from engine.cpp: see its copyright and BUILDLIC.TXT.
#include "android_engine_lookup.h"
#include <math.h>
#include <stdlib.h>

// Exact Build constants and fixed-point rounding, with no engine state.
#define BANG2RAD (3.14159265358979323846f * (1.f/1024.f))
static inline int32_t klabs(int32_t a) { return abs(a); }
static inline int32_t fix16_from_float(float a) { return (int32_t)(a * 0x00010000 + (a >= 0 ? 0.5f : -0.5f)); }

#include "engine_lookup_msqrt.inc"

extern "C" void AndroidInitSqrtTables(uint16_t *sqrtable, uint16_t *shlookup, uint16_t *sqrtable_old)
{
#include "engine_lookup_sqrt.inc"
}
extern "C" void AndroidInitAngleTables(int16_t *sintable, int16_t *radarang, int32_t *qradarang)
{
    int32_t i;
#include "engine_lookup_angles.inc"
}
extern "C" void AndroidInitBrightnessTable(char (*britable)[256])
{
#include "engine_lookup_brightness.inc"
}
