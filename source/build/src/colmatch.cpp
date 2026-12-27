#include "compat.h"
#include "colmatch_context.h"

static constexpr auto FASTPALCOLDEPTH = ColmatchState::ColorDepth;
static constexpr auto FASTPALRIGHTSHIFT = ColmatchState::RightShift;
static constexpr auto FASTPALRGBDIST = ColmatchState::RgbDistanceSize;
static constexpr auto FASTPALGRIDSIZ = ColmatchState::GridSize;
static constexpr auto FASTPALCOLDIST = ColmatchState::ColorDistanceSize;
static constexpr auto FASTPALCOLDISTMASK = FASTPALCOLDIST - 1;
static constexpr auto COLRESULTSIZ = ColmatchState::ResultCount;

//
// paletteInitClosestColor
//
void EDukeColmatchInitScale(ColmatchState *state, int32_t rscale, int32_t gscale, int32_t bscale)
{
    int32_t j = 0;
    for (bssize_t i=256; i>=0; i--)
    {
        //j = (i-64)*(i-64);
        state->rdist[i] = state->rdist[FASTPALCOLDEPTH*2-i] = j*rscale;
        state->gdist[i] = state->gdist[FASTPALCOLDEPTH*2-i] = j*gscale;
        state->bdist[i] = state->bdist[FASTPALCOLDEPTH*2-i] = j*bscale;
        j += FASTPALRGBDIST-(i<<1);
    }
}
void EDukeColmatchInitMap(ColmatchState *state, uint8_t const * const pal)
{
    Bmemset(state->colhere,0,sizeof(state->colhere));
    Bmemset(state->colhead,0,sizeof(state->colhead));

    Bmemcpy(state->colmatch_palette, pal, sizeof(state->colmatch_palette));

    char const *pal1 = (char const *)&pal[768-3];
    for (bssize_t i=255; i>=0; i--,pal1-=3)
    {
        int32_t const j = (pal1[0]>>FASTPALRIGHTSHIFT)*FASTPALGRIDSIZ*FASTPALGRIDSIZ
            + (pal1[1]>>FASTPALRIGHTSHIFT)*FASTPALGRIDSIZ + (pal1[2]>>FASTPALRIGHTSHIFT)
            + FASTPALGRIDSIZ*FASTPALGRIDSIZ + FASTPALGRIDSIZ + 1;
        if (bitmap_test(state->colhere, j)) state->colnext[i] = state->colhead[j]; else state->colnext[i] = -1;
        state->colhead[j] = i;
        bitmap_set(state->colhere, j);
    }

    EDukeColmatchFlush(state);
}
void EDukeColmatchInitGrid(ColmatchState *state)
{
    int i = 0;
    int32_t x, y, z;
    for (x=-FASTPALGRIDSIZ*FASTPALGRIDSIZ; x<=FASTPALGRIDSIZ*FASTPALGRIDSIZ; x+=FASTPALGRIDSIZ*FASTPALGRIDSIZ)
        for (y=-FASTPALGRIDSIZ; y<=FASTPALGRIDSIZ; y+=FASTPALGRIDSIZ)
            for (z=-1; z<=1; z++)
                state->colscan[i++] = x+y+z;
    i = state->colscan[13]; state->colscan[13] = state->colscan[26]; state->colscan[26] = i;

    for (i = 0; i < FASTPALCOLDIST/2; i++)
        state->coldist[i] = i;
    for (; i < FASTPALCOLDIST; i++)
        state->coldist[i] = FASTPALCOLDIST-i;
}

void EDukeColmatchFlush(ColmatchState *state)
{
    Bmemset(state->colmatchresults, 0, COLRESULTSIZ * sizeof(uint32_t));
    state->numcolmatchresults = 0;
}

// Finds a color index in [0 .. lastokcol] closest to (r, g, b).
// <lastokcol> must be in [0 .. 255].
int32_t EDukeColmatchFind(ColmatchState *state, int32_t *cachedLimit, int32_t const r, int32_t const g, int32_t const b, int32_t const lastokcol, uint8_t const * const blacklist)
{
#ifdef DEBUGGINGAIDS
    Bassert(lastokcol >= 0 && lastokcol <= 255);
#endif
    bool flushcache = false;

    if (lastokcol != *cachedLimit)
        flushcache = true;
    else
    {
        if (blacklist)
        {
            if (memcmp(state->cache_blacklist, blacklist, sizeof(state->cache_blacklist)) != 0)
                flushcache = true;
        }
        else
        {
            for (bsize_t i = 0; i < ARRAY_SIZE(state->cache_blacklist); i++)
            {
                if (state->cache_blacklist[i])
                {
                    flushcache = true;
                    break;
                }
            }
        }
    }

    if (flushcache)
    {
        EDukeColmatchFlush(state);

        *cachedLimit = lastokcol;
        if (blacklist)
            Bmemcpy(state->cache_blacklist, blacklist, sizeof(state->cache_blacklist));
        else
            Bmemset(state->cache_blacklist, 0, sizeof(state->cache_blacklist));
    }

    uint32_t const col = r | (g<<8) | (b<<16);

    int mindist = -1;

    int const k = (state->numcolmatchresults > COLRESULTSIZ) ? COLRESULTSIZ : state->numcolmatchresults;

    if (!state->numcolmatchresults) goto skip;

    if (col == (state->colmatchresults[(state->numcolmatchresults-1) & (COLRESULTSIZ-1)] & 0x00ffffff))
        return state->colmatchresults[(state->numcolmatchresults-1) & (COLRESULTSIZ-1)]>>24;

    int i;

    for (i = 0; i <= k-4; i+=4)
    {
        if (col == (state->colmatchresults[i]   & 0x00ffffff)) { mindist = i; break; }
        if (col == (state->colmatchresults[i+1] & 0x00ffffff)) { mindist = i+1; break; }
        if (col == (state->colmatchresults[i+2] & 0x00ffffff)) { mindist = i+2; break; }
        if (col == (state->colmatchresults[i+3] & 0x00ffffff)) { mindist = i+3; break; }
    }

    if (mindist == -1)
    for (; i < k; i++)
        if (col == (state->colmatchresults[i] & 0x00ffffff)) { mindist = i; break; }

    if (mindist != -1)
    {
        uint32_t const idx = state->colmatchresults[mindist]>>24;
        if (idx <= (unsigned)lastokcol && (blacklist == nullptr || !bitmap_test(blacklist, idx)))
            return idx;
    }

skip:
    i = EDukeColmatchFindNoCache(state, r, g, b, lastokcol, blacklist);
    state->colmatchresults[state->numcolmatchresults++ & (COLRESULTSIZ-1)] = col | (i << 24);
    return i;
}

int32_t EDukeColmatchFindNoCache(ColmatchState const *state, int32_t r, int32_t g, int32_t b, int32_t const lastokcol, uint8_t const * const blacklist)
{
#ifdef DEBUGGINGAIDS
    Bassert(lastokcol >= 0 && lastokcol <= 255);
#endif

    int const j = (r>>FASTPALRIGHTSHIFT)*FASTPALGRIDSIZ*FASTPALGRIDSIZ
        + (g>>FASTPALRIGHTSHIFT)*FASTPALGRIDSIZ + (b>>FASTPALRIGHTSHIFT)
        + FASTPALGRIDSIZ*FASTPALGRIDSIZ
        + FASTPALGRIDSIZ + 1;

    int const minrdist = state->rdist[state->coldist[r&FASTPALCOLDISTMASK]+FASTPALCOLDEPTH];
    int const mingdist = state->gdist[state->coldist[g&FASTPALCOLDISTMASK]+FASTPALCOLDEPTH];
    int const minbdist = state->bdist[state->coldist[b&FASTPALCOLDISTMASK]+FASTPALCOLDEPTH];

    int mindist = min(minrdist, mingdist);
    mindist = min(mindist, minbdist) + 1;

    r = FASTPALCOLDEPTH-r, g = FASTPALCOLDEPTH-g, b = FASTPALCOLDEPTH-b;

    int retcol = -1;

    for (bssize_t k=26; k>=0; k--)
    {
        int i = state->colscan[k]+j;

        if (!bitmap_test(state->colhere, i))
            continue;

        i = state->colhead[i];

        do
        {
            char const * const pal1 = (char const *)&state->colmatch_palette[i*3];
            int dist = state->gdist[pal1[1]+g];

            if (dist >= mindist || i > lastokcol || (blacklist != nullptr && bitmap_test(blacklist, i))) continue;
            if ((dist += state->rdist[pal1[0]+r]) >= mindist) continue;
            if ((dist += state->bdist[pal1[2]+b]) >= mindist) continue;

            mindist = dist;
            retcol = i;
        }
        while ((i = state->colnext[i]) >= 0);
    }

    if (retcol >= 0)
        return retcol;

    mindist = INT32_MAX;

    for (bssize_t i = 0; i <= lastokcol; ++i)
    {
        if (blacklist != nullptr && bitmap_test(blacklist, i))
            continue;

        char const * const pal1 = (char const *)&state->colmatch_palette[i*3];
        int dist = state->gdist[pal1[1]+g];

        if (dist >= mindist) continue;
        if ((dist += state->rdist[pal1[0]+r]) >= mindist) continue;
        if ((dist += state->bdist[pal1[2]+b]) >= mindist) continue;

        mindist = dist;
        retcol = i;
    }

    return retcol;
}

#include "colmatch_client.inc"
