// Included in the source-built and generated NBlood voxmodel.cpp clients.
// The decoder owns no provider, mutable model state, or cache. Both VFS files
// and RFF memory use this original-index first-mip GL conversion.
#include "kvx_decoder.h"

static int32_t loadKVXMemoryForGL(uint8_t const *bytes, int32_t length)
{
    KVXMipView mip{};
    KVXFileView file{};
    if (length <= 0 || !EDukeKVXDecodeFile(bytes, size_t(length), KVXColumnMode::PackedGL, &mip, 1, &file))
        return -1;

    voxsiz.x = mip.size[0];
    voxsiz.y = mip.size[1];
    voxsiz.z = mip.size[2];
    voxpiv.x = float(mip.pivot256[0]) * (1.f/256.f);
    voxpiv.y = float(mip.pivot256[1]) * (1.f/256.f);
    voxpiv.z = float(mip.pivot256[2]) * (1.f/256.f);

    struct LoadState
    {
        int32_t pal[256];
        int32_t lastx = -1, lasty = -1, z1 = 0;
    } state{};
    for (uint32_t i = 0; i < 256; ++i)
    {
        auto const c = file.palette + i * 3;
        uint32_t const packed = (uint32_t(c[0]) << 18) + (uint32_t(c[1]) << 10) +
                                (uint32_t(c[2]) << 2) + (i << 24);
        state.pal[i] = B_LITTLE32(packed);
    }

    alloc_vbit();
    for (vcolhashsizm1 = 4096; vcolhashsizm1 < (int32_t(mip.length) >> 1); vcolhashsizm1 <<= 1)
    {
        // Same hash capacity rule as the original first-mip converter.
    }
    --vcolhashsizm1;
    alloc_vcolhashead();

    bool const ok = EDukeKVXVisitSlabs(&mip, &state,
        [](void *opaque, int32_t x, int32_t y, uint8_t z, uint8_t count, uint8_t flags, uint8_t const *colors)
        {
            auto &s = *static_cast<LoadState *>(opaque);
            if (x != s.lastx || y != s.lasty)
            {
                s.lastx = x;
                s.lasty = y;
                s.z1 = 0;
            }
            int32_t const j = x * yzsiz + y * voxsiz.z;
            if (!(flags & 16))
                setzrange1(vbit, j + s.z1, j + z);
            s.z1 = int32_t(z) + count;
            setzrange1(vbit, j + z, j + s.z1);
            for (int32_t n = 0; n < count; ++n)
                putvox(x, y, int32_t(z) + n, s.pal[colors[n]]);
        });
    if (!ok)
    {
        DO_FREE_AND_NULL(vbit);
        DO_FREE_AND_NULL(vcol);
        DO_FREE_AND_NULL(vcolhashead);
        vnum = vmax = 0;
        return -1;
    }
    return 0;
}

static int32_t loadkvx(const char *filnam)
{
    const buildvfs_kfd fil = kopen4load(filnam, 0);
    if (fil == buildvfs_kfd_invalid)
        return -1;
    int32_t const length = kfilelength(fil);
    if (length <= 0)
    {
        kclose(fil);
        return -1;
    }
    auto const bytes = static_cast<uint8_t *>(Xmalloc(length));
    auto const got = kread(fil, bytes, length);
    kclose(fil);
    int32_t const result = got == length ? loadKVXMemoryForGL(bytes, length) : -1;
    Xfree(bytes);
    return result;
}
