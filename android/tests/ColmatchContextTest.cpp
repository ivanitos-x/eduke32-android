#include "colmatch.h"
#include "colmatch_context.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <random>

using ColorPalette = std::array<uint8_t, 768>;
using Blacklist = std::array<uint8_t, 32>;

#define DECLARE(prefix)                                                                                \
    extern "C" void prefix##Scale(int32_t, int32_t, int32_t);                                          \
    extern "C" void prefix##Map(uint8_t const *);                                                     \
    extern "C" void prefix##Grid();                                                                  \
    extern "C" void prefix##Flush();                                                                 \
    extern "C" int32_t prefix##Find(int32_t, int32_t, int32_t, int32_t, uint8_t const *);                \
    extern "C" int32_t prefix##FindNoCache(int32_t, int32_t, int32_t, int32_t, uint8_t const *)

DECLARE(legacyA);
DECLARE(legacyB);
DECLARE(legacyDefault);

namespace
{
struct PaletteApi
{
    decltype(legacyAScale) *scale;
    decltype(legacyAMap) *map;
    decltype(legacyAGrid) *grid;
    decltype(legacyAFlush) *flush;
    decltype(legacyAFind) *find;
    decltype(legacyAFindNoCache) *findNoCache;
};

#define API(prefix) { prefix##Scale, prefix##Map, prefix##Grid, prefix##Flush, prefix##Find, prefix##FindNoCache }

void expect(int actual, int expected, char const *phase)
{
    if (actual == expected)
        return;
    std::fprintf(stderr, "Colmatch mismatch in %s: %d instead of %d\n", phase, actual, expected);
    std::abort();
}

struct ContextPair
{
    PaletteApi reference;
    ColmatchState state{};
    int32_t cachedLimit = 255;

    void scale(int r, int g, int b)
    {
        reference.scale(r, g, b);
        EDukeColmatchInitScale(&state, r, g, b);
    }

    void map(ColorPalette const &palette)
    {
        reference.map(palette.data());
        EDukeColmatchInitMap(&state, palette.data());
    }

    void grid()
    {
        reference.grid();
        EDukeColmatchInitGrid(&state);
    }

    void flush()
    {
        reference.flush();
        EDukeColmatchFlush(&state);
        expect(state.numcolmatchresults, 0, "flush count");
    }

    int find(int r, int g, int b, int limit = 255, uint8_t const *blacklist = nullptr)
    {
        expect(EDukeColmatchFindNoCache(&state, r, g, b, limit, blacklist),
               reference.findNoCache(r, g, b, limit, blacklist), "uncached lookup");
        auto const actual = EDukeColmatchFind(&state, &cachedLimit, r, g, b, limit, blacklist);
        expect(actual, reference.find(r, g, b, limit, blacklist), "cached lookup");
        return actual;
    }
};

void checkDefault(ColorPalette const &palette)
{
    PaletteApi const old = API(legacyDefault);
    old.scale(1, 2, 3);
    old.grid();
    old.map(palette.data());
    paletteInitClosestColorScale(1, 2, 3);
    paletteInitClosestColorGrid();
    paletteInitClosestColorMap(palette.data());
    Blacklist blacklist{};
    blacklist[0] = 0x02;
    for (unsigned n = 0; n < 256; ++n)
    {
        auto const mask = n % 2 ? blacklist.data() : nullptr;
        if ((n % 7) == 0)
        {
            old.flush();
            paletteFlushClosestColor();
        }
        expect(paletteGetClosestColorWithBlacklist(n, 255-n, n/2, 127, mask),
               old.find(n, 255-n, n/2, 127, mask), "default wrapper cached lookup");
        expect(paletteGetClosestColorWithBlacklistNoCache(n, 255-n, n/2, 127, mask),
               old.findNoCache(n, 255-n, n/2, 127, mask), "default wrapper uncached lookup");
    }
}
}

int main()
{
    ContextPair a{API(legacyA)};
    ContextPair b{API(legacyB)};
    auto random = std::mt19937(0xc010);
    ColorPalette flat{}, varied{};
    flat.fill(7);
    for (auto &color : varied) color = uint8_t(random());
    a.grid();
    b.grid();
    a.scale(1, 1, 1);
    b.scale(1, 2, 3);
    a.map(flat);
    b.map(varied);
    expect(a.find(7, 7, 7), 0, "palette tie");
    Blacklist mask{};
    mask[0] = 1;
    expect(a.find(7, 7, 7, 255, mask.data()), 1, "blacklist breaks tie");
    expect(a.find(7, 7, 7, 255), 0, "blacklist removal");
    a.find(0, 0, 0, 0);
    b.find(255, 255, 255);

    // A scale update keeps the cached result until an explicit flush.
    flat[0] = 24;
    flat[1] = flat[2] = flat[3] = flat[5] = 0;
    flat[4] = 24;
    a.map(flat);
    a.scale(1, 100, 1);
    expect(a.find(0, 0, 0, 1), 0, "initial weighted lookup");
    a.scale(100, 1, 1);
    expect(a.find(0, 0, 0, 1), 0, "scale preserves existing cache");
    a.flush();
    expect(a.cachedLimit, 1, "flush preserves cutoff");
    expect(a.find(0, 0, 0, 1), 1, "flush exposes new weights");

    a.map(varied);
    a.flush();
    b.flush();
    for (unsigned i = 0; i < 4608; ++i)
    {
        a.find(i & 255, (i >> 8) & 255, 211);
        b.find(255 - (i & 255), 17, (i >> 8) & 255);
    }
    expect(a.state.numcolmatchresults, 4608, "first cache ring wraps");
    expect(b.state.numcolmatchresults, 4608, "second cache ring wraps");
    a.find(255, 17, 211);
    b.find(0, 17, 17);
    a.find(0, 0, 211);
    b.find(255, 17, 0);

    for (unsigned i = 0; i < 2048; ++i)
    {
        for (auto &value : mask) value = uint8_t(random());
        mask[0] &= 0xfe;
        auto const r = random() & 255;
        auto const g = random() & 255;
        auto const bValue = random() & 255;
        auto const limit = random() & 255;
        a.find(r, g, bValue, limit, i % 2 ? mask.data() : nullptr);
        b.find(bValue, g, r, 255-limit, i % 2 ? nullptr : mask.data());
    }
    checkDefault(varied);
    std::puts("PASS colmatch A/B: six APIs, ties, RGB edges, blacklist, flush, 4096-entry wrap and interleaved contexts");
}
