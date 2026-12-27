#include "softsurface.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

namespace
{
constexpr unsigned guardPixels = 4;

void require(bool condition)
{
    if (!condition) std::abort();
}

template <typename Pixel>
void checkBlit(vec2_t source, vec2_t dest, unsigned padding, unsigned bpp, std::mt19937 &random)
{
    require(softsurface_initialize(source, dest));
    auto const pixels = softsurface_getBuffer();
    for (int i = 0; i < source.x * source.y; ++i) pixels[i] = uint8_t(random());

    std::array<uint8_t, 256 * 4> palette;
    for (auto &value : palette) value = uint8_t(random());
    constexpr bool narrow = sizeof(Pixel) == 2;
    softsurface_setPalette(palette.data(), narrow ? 0xf800 : 0xff0000,
                           narrow ? 0x07e0 : 0xff00, narrow ? 0x001f : 0xff);

    auto const pitch = unsigned(dest.x) + padding;
    constexpr auto sentinel = static_cast<Pixel>(0xabba4aeeu);
    std::vector<Pixel> actual(size_t(pitch) * dest.y + guardPixels * 2, sentinel);
    auto expected = actual;
    auto const xScale = (int64_t(source.x) * 65536) / dest.x;
    auto const yScale = (int64_t(dest.y) * 65536) / source.y;
    auto const written = (source.y * yScale) / 65536;

    int sy = 0;
    for (int dy = 0; dy < written; ++dy)
    {
        while (((sy + 1) * yScale) / 65536 <= dy) ++sy;
        for (int dx = 0; dx < dest.x; ++dx)
        {
            auto const srcX = source.x == dest.x ? dx : std::min<int64_t>(source.x - 1, (dx + 1) * xScale / 65536);
            auto const color = palette.data() + pixels[sy * source.x + srcX] * 4;
            auto const packed = narrow ? ((color[0] / 8) << 11) | ((color[1] / 4) << 5) | (color[2] / 8)
                                       : (color[0] << 16) | (color[1] << 8) | color[2];
            expected[guardPixels + size_t(dy) * pitch + dx] = static_cast<Pixel>(packed);
        }
    }

    auto const output = actual.data() + guardPixels;
    if (!padding)
        softsurface_blitBuffer(reinterpret_cast<uint32_t *>(output), bpp);
    else
        softsurface_blitBuffer(output, bpp, pitch * sizeof(Pixel));
    if (actual != expected)
    {
        auto const at = std::mismatch(actual.begin(), actual.end(), expected.begin());
        std::fprintf(stderr, "Pixel mismatch: %dx%d to %dx%d, %u bpp, %u padding, offset %zu\n",
                     source.x, source.y, dest.x, dest.y, bpp, padding, size_t(at.first - actual.begin()));
        std::abort();
    }
    softsurface_destroy();
}
}

int main()
{
    require(!softsurface_initialize({0, 3}, {10, 6}));
    require(!softsurface_initialize({5, 0}, {10, 6}));
    require(!softsurface_initialize({5, 3}, {0, 6}));
    require(!softsurface_initialize({5, 3}, {10, 0}));
    require(!softsurface_initialize({5, 3}, {10, 2}));
    uint32_t untouched = 0x12345678;
    softsurface_blitBuffer(&untouched, 32);
    require(untouched == 0x12345678);

    std::mt19937 random(0xed32);
    checkBlit<uint32_t>({5, 3}, {5, 3}, 0, 32, random);
    checkBlit<uint16_t>({67, 7}, {67, 7}, 5, 16, random);
    checkBlit<uint32_t>({7, 3}, {21, 7}, 1, 32, random);
    checkBlit<uint16_t>({8, 5}, {128, 20}, 0, 15, random);
    for (unsigned i = 0; i < 512; ++i)
    {
        vec2_t const source{1 + int32_t(random() % 128), 1 + int32_t(random() % 24)};
        vec2_t const dest{1 + int32_t(random() % 256), source.y + int32_t(random() % 48)};
        auto const padding = random() % 8;
        if (i % 2) checkBlit<uint16_t>(source, dest, padding, 16, random);
        else checkBlit<uint32_t>(source, dest, padding, 32, random);
    }
    std::puts("PASS software blit: zero sizes, identity, scaled and padded rows, 512 scalar parity cases");
}
