#pragma once
#include <cstddef>
#include <cstdint>

namespace AndroidVoxelCache
{
struct Layout
{
    size_t vertices, indices, pixels, total;
};

bool layout(int32_t quads, int32_t width, int32_t height, int32_t compressed, Layout &out);
// Buffers are borrowed. A failed decode may have written part of the destination.
bool decode(char const *source, int32_t compressed, char *destination, size_t expected);
}
