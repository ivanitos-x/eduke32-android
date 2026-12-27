#include "android_light_sort.h"
#include <algorithm>

extern "C" void AndroidSortLightIds(int16_t *ids, size_t count, const void *storage,
                                     size_t stride, size_t priorityOffset)
{
    if (count < 2) return;
    auto const *bytes = static_cast<unsigned char const *>(storage);
    std::sort(ids, ids + count, [=](int16_t a, int16_t b) {
        const unsigned char pa = bytes[size_t(a) * stride + priorityOffset];
        const unsigned char pb = bytes[size_t(b) * stride + priorityOffset];
        return pa != pb ? pa < pb : a < b;
    });
}
