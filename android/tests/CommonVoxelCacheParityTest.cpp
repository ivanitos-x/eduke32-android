// C++17. Link core_voxel_cache.cpp and the bundled lz4.c, with source/build/include.
#include "android_voxel_cache.h"
#include "lz4.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace AndroidVoxelCache;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed line %d: %s\n", __LINE__, #x); std::abort(); } } while (0)

int main()
{
    Layout sizes{};
    CHECK(layout(1, 1, 1, 1, sizes));
    CHECK(sizes.vertices == 80 && sizes.indices == 24 && sizes.pixels == 4 && sizes.total == 108);
    for (int bad : {INT32_MIN, -1, 0})
    {
        CHECK(!layout(bad, 1, 1, 1, sizes));
        CHECK(!layout(1, bad, 1, 1, sizes));
        CHECK(!layout(1, 1, bad, 1, sizes));
        CHECK(!layout(1, 1, 1, bad, sizes));
    }
    CHECK(!layout(INT32_MAX / 104 + 1, 1, 1, 1, sizes));
    CHECK(!layout(1, INT32_MAX, INT32_MAX, 1, sizes));
    CHECK(!layout(1, INT32_MAX / 4 + 1, 1, 1, sizes));
    CHECK(!layout(INT32_MAX / 104, 32, 1, 1, sizes)); // combined overflow
    int const width = (LZ4_MAX_INPUT_SIZE - 104) / 4;
    CHECK(layout(1, width, 1, 1, sizes) && sizes.total == LZ4_MAX_INPUT_SIZE);
    CHECK(!layout(1, width + 1, 1, 1, sizes));
    CHECK(layout(1, 1, 1, LZ4_compressBound(108), sizes));
    CHECK(!layout(1, 1, 1, LZ4_compressBound(108) + 1, sizes));
    CHECK(layout(7, 3, 5, 2, sizes));
    CHECK(sizes.vertices == 560 && sizes.indices == 168 && sizes.pixels == 60 && sizes.total == 788);

    std::array<char, 108> raw{};
    std::array<char, LZ4_COMPRESSBOUND(108)> packed{};
    std::array<char, 110> a{}, b{};
    a.fill(73);
    b.fill(91);
    auto compress = [&](int tag) {
        std::memset(raw.data(), tag, 80);
        std::memset(raw.data()+80, tag+1, 24);
        std::memset(raw.data()+104, tag+2, 4);
        int const n = LZ4_compress_default(raw.data(), packed.data(), 108, int(packed.size()));
        CHECK(n > 0 && layout(1, 1, 1, n, sizes));
        return n;
    };
    int n = compress(10);
    CHECK(decode(packed.data(), n, a.data()+1, sizes.total));
    CHECK(!std::memcmp(raw.data(), a.data()+1, 108));
    auto const first = a;
    n = compress(40);
    CHECK(decode(packed.data(), n, b.data()+1, 108));
    CHECK(!std::memcmp(raw.data(), b.data()+1, 108) && a == first);
    auto const second = b;
    CHECK(!decode(packed.data(), n-1, a.data()+1, 108));
    CHECK(!decode(packed.data(), n, a.data()+1, 107));
    CHECK(!decode(packed.data(), n, a.data()+1, 109)); // valid stream, short output
    CHECK(!decode(nullptr, n, a.data()+1, 108));
    CHECK(!decode(packed.data(), n, nullptr, 108));
    CHECK(!decode(packed.data(), 0, a.data()+1, 108));
    CHECK(!decode(packed.data(), n, a.data()+1, size_t(INT32_MAX)+1));
    packed[0] = char(0xf0);
    CHECK(!decode(packed.data(), 1, a.data()+1, 108));
    CHECK(a.front()==73 && a.back()==73 && b.front()==91 && b.back()==91 && b==second);
    std::puts("PASS voxel layout, bounds, LZ4 integrity and independent buffers");
}
