#include "android_texture_mip.h"
#include <stddef.h>

void AndroidTexture_mipRGBA8(void *pixels, int32_t width, int32_t height)
{
    if (!pixels || width <= 0 || height <= 0) return;
    auto *const base = static_cast<unsigned char *>(pixels);
    auto *out = base;
    size_t const stride = size_t(width) * 4;
    int const rows = height > 1 ? height / 2 : 1;
    int const cols = width > 1 ? width / 2 : 1;
    for (int y = 0; y < rows; ++y)
    {
        auto const *row = base + size_t(2*y) * stride;
        for (int x = 0; x < cols; ++x, out += 4)
        {
            auto const *p = row + size_t(x) * 8;
            int sums[4] = {};
            int n = 0;
            auto add = [&](unsigned char const *sample) {
                if (!sample[3]) return;
                for (int c = 0; c < 4; ++c) sums[c] += sample[c];
                ++n;
            };
            // Consume the whole footprint before overwriting any source bytes.
            add(p);
            if (width > 1) add(p + 4);
            if (height > 1)
            {
                add(p + stride);
                if (width > 1) add(p + stride + 4);
            }
            for (int c = 0; c < 4; ++c)
            {
                int const v = sums[c];
                // Preserve Build's three-sample rounding, including 255 -> 254.
                out[c] = n == 4 ? (v + 2) >> 2 : n == 3 ? (v*85 + 128) >> 8 :
                         n == 2 ? (v + 1) >> 1 : v;
            }
        }
    }
}
