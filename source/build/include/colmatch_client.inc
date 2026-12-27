#include "colmatch.h"
#include "colmatch_context.h"

#ifndef COLMATCH_ENTRY
#define COLMATCH_ENTRY
#endif

static ColmatchState colmatchState;
static int32_t colmatchCachedLimit = 255;

COLMATCH_ENTRY void paletteInitClosestColorScale(int32_t r, int32_t g, int32_t b)
{
    EDukeColmatchInitScale(&colmatchState, r, g, b);
}

COLMATCH_ENTRY void paletteInitClosestColorMap(uint8_t const *pal)
{
    EDukeColmatchInitMap(&colmatchState, pal);
}

COLMATCH_ENTRY void paletteInitClosestColorGrid(void)
{
    EDukeColmatchInitGrid(&colmatchState);
}

COLMATCH_ENTRY void paletteFlushClosestColor(void)
{
    EDukeColmatchFlush(&colmatchState);
}

COLMATCH_ENTRY int32_t paletteGetClosestColorWithBlacklist(int32_t r, int32_t g, int32_t b,
                                                           int32_t limit, uint8_t const *blacklist)
{
#ifdef COLMATCH_CLIENT_VALIDATE_LIMIT
    Bassert(limit >= 0 && limit <= 255);
#endif
    return EDukeColmatchFind(&colmatchState, &colmatchCachedLimit, r, g, b, limit, blacklist);
}

COLMATCH_ENTRY int32_t paletteGetClosestColorWithBlacklistNoCache(int32_t r, int32_t g, int32_t b,
                                                                  int32_t limit, uint8_t const *blacklist)
{
#ifdef COLMATCH_CLIENT_VALIDATE_LIMIT
    Bassert(limit >= 0 && limit <= 255);
#endif
    return EDukeColmatchFindNoCache(&colmatchState, r, g, b, limit, blacklist);
}

#undef COLMATCH_ENTRY
