// NBlood's RFF provider retains resource-owned mip pointers and its native
// lock lifetime. Do not remap those bytes or adopt Duke's Ion Fury heuristic.
#include "kvx_decoder.h"

void qloadvoxel(int32_t nVoxel)
{
    static int nLastVoxel = 0;
    if ((unsigned)nVoxel >= kMaxVoxels)
        return;
    DICTNODE *hVox = gSysRes.Lookup(nVoxel, "KVX");
    if (!hVox)
    {
        LOG_F(ERROR, "Missing voxel #%d (max voxels: %d)", nVoxel, kMaxVoxels);
        return;
    }

    if (!hVox->lockCount)
        for (int i = 0; i < MAXVOXMIPS; ++i)
            voxoff[nLastVoxel][i] = 0;
    auto const pVox = static_cast<uint8_t const *>(gSysRes.Lock(hVox));
    KVXMipView mips[MAXVOXMIPS]{};
    KVXFileView file{};
    if (!EDukeKVXDecodeFileWithPolicy(pVox, size_t(hVox->size), KVXColumnMode::ClassicOffsets,
                                     mips, MAXVOXMIPS, &file, KVXMipPolicy::AllBounded))
    {
        for (int i = 0; i < MAXVOXMIPS; ++i)
            voxoff[nVoxel][i] = 0;
        if (pVox)
            gSysRes.Unlock(hVox);
        LOG_F(ERROR, "Invalid voxel #%d", nVoxel);
        return;
    }
    nLastVoxel = nVoxel;
    for (int i = 0; i < MAXVOXMIPS; ++i)
        voxoff[nVoxel][i] = size_t(i) < file.count ? reinterpret_cast<intptr_t>(mips[i].bytes) : 0;
}
