#include "compat.h"
#include "build.h"
#include "tilepacker_context.h"

#include <cstdio>
#include <random>
#include <string_view>

#define LEGACY(prefix)                                                         \
    void prefix##Init(uint32_t, uint32_t, uint32_t);                           \
    void prefix##Add(uint32_t, uint32_t, uint32_t);                            \
    char prefix##Pack(uint32_t);                                               \
    void prefix##Discard();                                                    \
    char prefix##Get(uint32_t, Tile *)
LEGACY(legacyA);
LEGACY(legacyB);

namespace
{
struct Storage
{
    TreeNode nodes[TilepackerNodeCount];
    Tile tiles[MAXPACKEDTILES];
    TreeNode rejects[TilepackerRejectCount];
    uint32_t heap, head, count;
};

struct Legacy
{
    decltype(legacyAInit) *init;
    decltype(legacyAAdd) *add;
    decltype(legacyAPack) *pack;
    decltype(legacyADiscard) *discard;
    decltype(legacyAGet) *get;
};

Storage atlasA, atlasB;
uint32_t nextA = TilepackerNonRootNodes - 1;
uint32_t nextB = TilepackerNonRootNodes - 1;
TilepackerContext const a{atlasA.nodes, atlasA.tiles, atlasA.rejects, &atlasA.heap, &nextA,
                          &atlasA.head, &atlasA.count, nullptr};
TilepackerContext const b{atlasB.nodes, atlasB.tiles, atlasB.rejects, &atlasB.heap, &nextB,
                          &atlasB.head, &atlasB.count, nullptr};
Legacy const oldA{legacyAInit, legacyAAdd, legacyAPack, legacyADiscard, legacyAGet};
Legacy const oldB{legacyBInit, legacyBAdd, legacyBPack, legacyBDiscard, legacyBGet};
std::string_view warning;

void expect(bool condition)
{
    if (!condition) std::abort();
}

void queue(TilepackerContext const &context, Legacy const &old, uint32_t sheet,
           uint32_t firstTile, std::mt19937 &random, unsigned width, unsigned height)
{
    EDukeTilepackerInit(&context, sheet, width, height);
    old.init(sheet, width, height);
    // At least two new entries avoids invoking the old singleton heap loop.
    for (unsigned i = 0; i < 4; ++i)
    {
        auto const w = 1 + random() % 16;
        auto const h = 1 + random() % 16;
        EDukeTilepackerAdd(&context, firstTile+i, w, h);
        old.add(firstTile+i, w, h);
    }
}

void verify(TilepackerContext const &context, Legacy const &old, uint32_t sheet,
            uint32_t firstTile, uint32_t lastTile)
{
    expect(EDukeTilepackerPack(&context, sheet) == old.pack(sheet));
    for (uint32_t uid = firstTile; uid < lastTile; ++uid)
    {
        Tile actual{}, expected{};
        auto const present = EDukeTilepackerGet(&context, uid, &actual);
        expect(present == old.get(uid, &expected) && present == EDukeTilepackerGet(&context, uid, nullptr));
        expect(actual.tilesheetID == expected.tilesheetID && actual.rect.u == expected.rect.u &&
               actual.rect.v == expected.rect.v && actual.rect.width == expected.rect.width &&
               actual.rect.height == expected.rect.height);
    }
}

bool owns(Storage const &atlas, TreeNode const *node)
{
    auto const address = reinterpret_cast<uintptr_t>(node);
    auto const start = reinterpret_cast<uintptr_t>(atlas.nodes);
    return address >= start && address - start < sizeof(atlas.nodes);
}
}

int main()
{
    std::mt19937 random(0xa71a5);
    for (unsigned sheet = 0; sheet < 24; ++sheet)
    {
        queue(a, oldA, sheet, 100 + sheet * 4, random, 14, 11);
        queue(b, oldB, sheet, 200 + sheet * 4, random, 23, 13);
        if (sheet % 3 == 2)
        {
            EDukeTilepackerDiscard(&b);
            oldB.discard();
        }
        verify(b, oldB, sheet, 200, 204 + sheet * 4);
        verify(a, oldA, sheet, 100, 104 + sheet * 4);
        expect(!EDukeTilepackerGet(&a, 200, nullptr) && !EDukeTilepackerGet(&b, 100, nullptr));
    }
    EDukeTilepackerInit(&a, 63, 256, 256);
    oldA.init(63, 256, 256);
    verify(a, oldA, 63, 100, 196);
    EDukeTilepackerInit(&b, 63, 256, 256);
    oldB.init(63, 256, 256);
    verify(b, oldB, 63, 200, 296);
    expect(owns(atlasA, atlasA.nodes[TilepackerNodeCount - 1].pChild0));
    expect(owns(atlasB, atlasB.nodes[TilepackerNodeCount - 1].pChild0));

    auto full = a;
    uint32_t heap = 4, next = 3;
    full.heapNodes = &heap;
    full.nextTreeNodeIndex = &next;
    full.warning = [](char const *message) { warning = message; };
    EDukeTilepackerAdd(&full, 999, 2, 2);
    expect(warning == "tilepacker: tilepacker_addTile(): out of nodes\n" && heap == 4 && next == 3);
    std::puts("PASS atlas A/B: 48 batches, stable child pointers, interleaved ownership and client warning callback");
}
