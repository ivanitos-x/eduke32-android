#include "tilepacker_context.h"

#if defined(__ANDROID__) && defined(__ELF__)
#define TILEPACKER_ENTRY __attribute__((visibility("protected")))
#else
#define TILEPACKER_ENTRY
#endif

TILEPACKER_ENTRY TreeNode nodes[TilepackerNodeCount];
TILEPACKER_ENTRY uint32_t heapNodes;
TILEPACKER_ENTRY uint32_t nextTreeNodeIndex = TilepackerNonRootNodes - 1;
TILEPACKER_ENTRY Tile tiles[MAXPACKEDTILES];
TILEPACKER_ENTRY TreeNode rejectQueue[TilepackerRejectCount];
TILEPACKER_ENTRY uint32_t rejectQueueHeadIndex;
TILEPACKER_ENTRY uint32_t numRejected;

#ifdef DEBUGGINGAIDS
static void tilepackerWarning(char const *message)
{
    OSD_Printf("%s", message);
}
#endif

static TilepackerContext const tilepackerContext{
    nodes, tiles, rejectQueue, &heapNodes, &nextTreeNodeIndex, &rejectQueueHeadIndex, &numRejected,
#ifdef DEBUGGINGAIDS
    tilepackerWarning
#else
    nullptr
#endif
};

TILEPACKER_ENTRY void tilepacker_initTilesheet(uint32_t sheet, uint32_t width, uint32_t height)
{
    EDukeTilepackerInit(&tilepackerContext, sheet, width, height);
}

TILEPACKER_ENTRY void tilepacker_addTile(uint32_t uid, uint32_t width, uint32_t height)
{
    EDukeTilepackerAdd(&tilepackerContext, uid, width, height);
}

TILEPACKER_ENTRY char tilepacker_pack(uint32_t sheet)
{
    return EDukeTilepackerPack(&tilepackerContext, sheet);
}

TILEPACKER_ENTRY void tilepacker_discardRejects()
{
    EDukeTilepackerDiscard(&tilepackerContext);
}

TILEPACKER_ENTRY char tilepacker_getTile(uint32_t uid, Tile *output)
{
    return EDukeTilepackerGet(&tilepackerContext, uid, output);
}

#undef TILEPACKER_ENTRY
