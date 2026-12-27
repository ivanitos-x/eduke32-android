#include "softsurface.h"
#ifdef EDUKE_SHARED_SOFTSURFACE_BLIT
#include "softsurface_blit.h"
#endif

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

#ifdef EDUKE_SHARED_SOFTSURFACE_BLIT
void checkIndependentContexts()
{
    std::array<uint32_t, 256> paletteA{};
    std::array<uint32_t, 256> paletteB{};
    for (unsigned i = 0; i < paletteA.size(); ++i)
    {
        paletteA[i] = i * 0x100;
        paletteB[i] = i * 0x10000;
    }
    uint8_t const pixelsA[] = { 1, 2, 3, 90, 91, 4, 5, 6, 92, 93 };
    uint8_t const pixelsB[] = { 21, 22, 23, 81, 24, 25, 26, 82 };
    uint16_t const columns[] = { 0, 1, 2 };
    SoftsurfaceBlitContext const a{ pixelsA, columns, paletteA.data(), 5, 2, 3, 2, 65536 };
    SoftsurfaceBlitContext const b{ pixelsB, columns, paletteB.data(), 4, 2, 3, 2, 65536 };
    std::array<uint32_t, 8> outA{};
    std::array<uint32_t, 8> outB{};
    EDukeSoftsurfaceBlit(nullptr, outB.data(), 32, 16);
    EDukeSoftsurfaceBlit(&a, outA.data(), 32, 16);
    EDukeSoftsurfaceBlit(&b, outB.data(), 24, 16);
    EDukeSoftsurfaceBlit(&a, outA.data(), 32, 16);
    require(outA == std::array<uint32_t, 8>{ 0x100, 0x200, 0x300, 0, 0x400, 0x500, 0x600, 0 });
    require(outB == std::array<uint32_t, 8>{ 0x150000, 0x160000, 0x170000, 0, 0x180000, 0x190000, 0x1a0000, 0 });
    std::puts("PASS shared blitter: interleaved caller-owned palettes, source pitches and padded output");
}
#endif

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
#ifdef EDUKE_SHARED_SOFTSURFACE_BLIT
    checkIndependentContexts();
#endif
}
