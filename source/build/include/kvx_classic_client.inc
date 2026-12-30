// Android Duke/SW Classic consumer: retain the game's cache ownership,
// palette/remapping rules and independent GL filename route. Only immutable
// file boundary/offset parsing is delegated to the common core.
#include "kvx_decoder.h"

int32_t qloadkvx(int32_t voxindex, const char *filename)
{
    if ((unsigned)voxindex >= MAXVOXELS || (paletteloaded & PALETTE_MAIN) != PALETTE_MAIN)
        return -1;
    const buildvfs_kfd fil = kopen4load(filename, 0);
    if (fil == buildvfs_kfd_invalid)
        return -1;
    int32_t const length = kfilelength(fil);
    if (length < 768 + 4)
    {
        kclose(fil);
        LOG_F(ERROR, "qloadkvx: file %s is truncated", filename);
        return -1;
    }
    auto const bytes = static_cast<uint8_t *>(Xmalloc(length));
    auto const got = kread(fil, bytes, length);
    kclose(fil);
    KVXMipView mips[MAXVOXMIPS]{};
    KVXFileView file{};
    if (got != length ||
        !EDukeKVXDecodeFile(bytes, size_t(length), KVXColumnMode::ClassicOffsets, mips, MAXVOXMIPS, &file))
    {
        LOG_F(ERROR, "qloadkvx: invalid primary mip in %s", filename);
        Xfree(bytes);
        return -1;
    }
    DLOG_IF_F(INFO, file.count < MAXVOXMIPS-1 && file.tail != KVXTail::End,
              "qloadkvx: only loaded %d mipmaps from %s, resave file in SLAB6X to resolve",
              int(file.count), filename);

    // Preserve the existing Android Classic palette packing exactly, including
    // its historic overlapping 4-byte writes. Do not replace this with the GL
    // palette or modify the original bytes; palette policy is a separate task.
    maxvoxcol = 0;
    for (uint32_t i = 0; i < 256; ++i)
    {
        auto const c = file.palette + i * 3;
        uint32_t const packed = B_LITTLE32((uint32_t(c[0])<<18) + (uint32_t(c[1])<<10) +
                                          (uint32_t(c[2])<<2) + (i<<24));
        Bmemcpy(voxpal + i, &packed, sizeof(packed));
    }

    uint8_t bitmap[bitmap_size(256)];
    for (size_t i = 0; i < file.count; ++i)
    {
        auto const &mip = mips[i];
        voxlock[voxindex][i] = CACHE1D_PERMANENT;
        g_cache.allocateBlock(&voxoff[voxindex][i], int32_t(mip.length), &voxlock[voxindex][i]);
        char *ptr = reinterpret_cast<char *>(voxoff[voxindex][i]);
        Bmemcpy(ptr, mip.bytes, mip.length);
        if (i == 0)
            getVoxelColorMap(ptr, bitmap);
        else
            applyVoxelColorMap(ptr, bitmap);
    }
    Xfree(bytes);

#ifdef USE_OPENGL
    if (voxmodels[voxindex])
    {
        voxfree(voxmodels[voxindex]);
        voxmodels[voxindex] = NULL;
    }
    Xfree(voxfilenames[voxindex]);
    voxfilenames[voxindex] = Xstrdup(filename);
#endif
    g_haveVoxels = 1;
    return 0;
}
