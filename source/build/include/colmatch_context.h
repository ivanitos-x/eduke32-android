#ifndef EDUKE_COLMATCH_CONTEXT_H
#define EDUKE_COLMATCH_CONTEXT_H

#include <stdint.h>

struct ColmatchState
{
    enum
    {
        ColorDepth = 256,
        RightShift = 3,
        RgbDistanceSize = ColorDepth * 2 + 1,
        GridSize = ColorDepth >> RightShift,
        GridCells = (GridSize + 2) * (GridSize + 2) * (GridSize + 2),
        ColorDistanceSize = 1 << RightShift,
        ResultCount = 4096,
    };

    int32_t rdist[RgbDistanceSize], gdist[RgbDistanceSize], bdist[RgbDistanceSize];
    char colhere[(GridCells + 7) >> 3];
    char colhead[GridCells];
    int32_t colnext[ColorDepth];
    uint8_t coldist[ColorDistanceSize];
    int32_t colscan[27];
    uint8_t colmatch_palette[ColorDepth * 3];
    uint32_t colmatchresults[ResultCount];
    int32_t numcolmatchresults;
    uint32_t cache_blacklist[8];
};

// Zero-initialize the state. Keep the cached limit in a separate scalar,
// initialized to 255, so the arrays use zero-filled storage.
extern "C" {
void EDukeColmatchInitScale(ColmatchState *state, int32_t r, int32_t g, int32_t b);
void EDukeColmatchInitMap(ColmatchState *state, uint8_t const *palette);
void EDukeColmatchInitGrid(ColmatchState *state);
void EDukeColmatchFlush(ColmatchState *state);
int32_t EDukeColmatchFind(ColmatchState *state, int32_t *cachedLimit, int32_t r, int32_t g, int32_t b,
                         int32_t limit, uint8_t const *blacklist);
int32_t EDukeColmatchFindNoCache(ColmatchState const *state, int32_t r, int32_t g, int32_t b,
                                int32_t limit, uint8_t const *blacklist);
}

#endif
