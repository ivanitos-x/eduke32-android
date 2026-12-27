#ifndef EDUKE_TILEPACKER_CONTEXT_H
#define EDUKE_TILEPACKER_CONTEXT_H

#include "tilepacker.h"

struct TreeNode
{
    TreeNode *pParent, *pChild0, *pChild1;
    TileRect rect;
    uint32_t maxSide;
    uint32_t tileUID;
};

constexpr uint32_t TilepackerNonRootNodes = MAXPACKEDTILES * 2;
constexpr uint32_t TilepackerNodeCount = TilepackerNonRootNodes + MAXTILESHEETS;
constexpr uint32_t TilepackerRejectCount = MAXPACKEDTILES - 1;

// The caller keeps the arrays at stable addresses for the lifetime of a sheet.
struct TilepackerContext
{
    TreeNode *nodes;
    Tile *tiles;
    TreeNode *rejectQueue;
    uint32_t *heapNodes;
    uint32_t *nextTreeNodeIndex;
    uint32_t *rejectQueueHeadIndex;
    uint32_t *numRejected;
    void (*warning)(char const *message);
};

extern "C" {
void EDukeTilepackerInit(TilepackerContext const *state, uint32_t sheet, uint32_t width, uint32_t height);
void EDukeTilepackerAdd(TilepackerContext const *state, uint32_t uid, uint32_t width, uint32_t height);
char EDukeTilepackerPack(TilepackerContext const *state, uint32_t sheet);
void EDukeTilepackerDiscard(TilepackerContext const *state);
char EDukeTilepackerGet(TilepackerContext const *state, uint32_t uid, Tile *output);
}

#endif
