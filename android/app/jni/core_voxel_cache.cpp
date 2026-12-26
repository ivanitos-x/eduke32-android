#include "android_voxel_cache.h"
#include "lz4.h"

namespace AndroidVoxelCache
{
bool layout(int32_t quads, int32_t width, int32_t height, int32_t compressed, Layout &out)
{
    if (compressed <= 0 || quads <= 0 || width <= 0 || height <= 0)
        return false;

    uint64_t const pixels = uint64_t(width) * height;
    if (pixels > INT32_MAX / 4 || quads > INT32_MAX / 104)
        return false;

    uint64_t const total = 104ULL * quads + 4 * pixels;
    if (total > INT32_MAX || compressed > LZ4_compressBound(int(total)))
        return false;

    out = {size_t(quads) * 80, size_t(quads) * 24, size_t(pixels) * 4, size_t(total)};
    return true;
}

bool decode(char const *source, int32_t compressed, char *destination, size_t expected)
{
    return source && destination && compressed > 0 && expected > 0 && expected <= INT32_MAX &&
           LZ4_decompress_safe(source, destination, compressed, int(expected)) == int(expected);
}
}
