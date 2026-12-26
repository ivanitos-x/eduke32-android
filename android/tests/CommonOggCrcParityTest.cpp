// Build once normally and again with EDUKE_SHARED_OGG_CRC and core_ogg_crc.cpp.
// Only synthetic page bytes are used. No decoder, device or sound bank is needed.
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <vector>
#include "compat.h"
// MSVC emits unused allocator wrappers from compat.h. Link the real allocator
// support objects on that platform, but not the engine-wide logging runtime.
// The CRC fixture must never invoke this fatal allocator diagnostic; if it
// does, terminate rather than pretending allocation or logging succeeded.
#ifdef _WIN32
#include "log.h"
namespace loguru {
void log_and_abort(int, char const *, char const *file, unsigned line, char const *, ...)
{
    std::fprintf(stderr, "Unexpected allocator failure in CRC fixture at %s:%u\n", file, line);
    std::abort();
}
}
#endif



// Fail if the checksum path ever enters the local Ogg allocator.
#undef Xmalloc
#undef Xcalloc
#undef Xrealloc
#undef Xfree
#define Xmalloc(...) (std::abort(), static_cast<void *>(nullptr))
#define Xcalloc(...) Xmalloc()
#define Xrealloc(...) Xmalloc()
#define Xfree(...) std::abort()
#define OGG_IMPL
#include "minivorbis.h"

static uint32_t reference(uint32_t crc, unsigned char const *bytes, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        crc ^= uint32_t(bytes[i]) << 24;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc << 1) ^ ((crc >> 31) ? 0x04c11db7u : 0u);
    }
    return crc;
}

int main()
{
    ogg_page_checksum_set(nullptr);
    unsigned cases = 0;
    uint32_t digest = 0;
    for (long segments : {0, 1, 2, 4, 5, 6, 7, 8, 255})
    for (long length : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 255, 256, 4097, 65025})
    {
        long const size = 27 + segments;
        std::vector<unsigned char> header(size + 2), body(length + 2);
        for (size_t i=0; i<header.size(); ++i) header[i] = static_cast<unsigned char>(i*79 + length);
        for (size_t i=0; i<body.size(); ++i) body[i] = static_cast<unsigned char>(i*53 + (i>>7) + segments);
        auto expected = header;
        auto const original = body;
        for (int i=22; i<26; ++i) expected[1+i] = 0;
        auto crc = reference(0, expected.data()+1, size);
        crc = reference(crc, body.data()+1, length);
        for (int i=0; i<4; ++i) expected[23+i] = static_cast<unsigned char>(crc >> (8*i));
        ogg_page page{header.data()+1, size, length ? body.data()+1 : nullptr, length};
        for (int pass=0; pass<2; ++pass)
        {
            ogg_page_checksum_set(&page);
            if (header != expected || body != original) return 1;
        }
        digest = reference(digest, header.data()+1, size);
        ++cases;
    }
    if (digest != 0x5fc773ffu) return 1;
    std::printf("PASS %u page CRC cases, digest %08x\n", cases, digest);
}
