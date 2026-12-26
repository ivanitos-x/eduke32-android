/*
 * Host characterization of the unmodified Build codec API. Compile this file,
 * source/build/src/lz4.c and source/build/src/xxhash.c with source/build/include.
 * No game files or external fixtures are needed.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LZ4_STATIC_LINKING_ONLY
#include "lz4.h"
#include "xxhash_config.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
#define DATA_SIZE 4096

static void fill_noise(unsigned char *p, size_t n)
{
    uint32_t state = UINT32_C(0x17ab9803);
    for (size_t i = 0; i < n; ++i) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        p[i] = (unsigned char)state;
    }
}

static int test_hashes(const unsigned char *data, size_t size)
{
    XXH3_state_t *s3 = XXH3_createState();
    XXH32_state_t *s32 = XXH32_createState();
    XXH64_state_t *s64 = XXH64_createState();
    CHECK(s3 && s32 && s64);
    CHECK(XXH_versionNumber() == XXH_VERSION_NUMBER);
    CHECK(XXH32("", 0, 0) == UINT32_C(0x02cc5d05));
    CHECK(XXH64("", 0, 0) == UINT64_C(0xef46db3751d8e999));
    CHECK(XXH32("abc", 3, 0) == UINT32_C(0x32d153ff));
    CHECK(XXH64("abc", 3, 0) == UINT64_C(0x44bc2cf5ad770999));
    CHECK(XXH3_64bits("", 0) == UINT64_C(0x2d06800538d394c2));
    XXH128_hash_t empty = XXH3_128bits("", 0);
    CHECK(empty.low64 == UINT64_C(0x6001c324468d497f));
    CHECK(empty.high64 == UINT64_C(0x99aa06d3014798d8));
    for (unsigned seed = 0; seed < 2; ++seed) {
        CHECK(XXH32_reset(s32, seed) == XXH_OK);
        CHECK(XXH64_reset(s64, seed) == XXH_OK);
        CHECK(XXH3_64bits_reset_withSeed(s3, seed) == XXH_OK);
        for (size_t i = 0; i < size; i += 37) {
            size_t n = size - i < 37 ? size - i : 37;
            CHECK(XXH32_update(s32, data + i, n) == XXH_OK);
            CHECK(XXH64_update(s64, data + i, n) == XXH_OK);
            CHECK(XXH3_64bits_update(s3, data + i, n) == XXH_OK);
        }
        CHECK(XXH32_digest(s32) == XXH32(data, size, seed));
        CHECK(XXH64_digest(s64) == XXH64(data, size, seed));
        CHECK(XXH3_64bits_digest(s3) == XXH3_64bits_withSeed(data, size, seed));
        CHECK(XXH3_128bits_reset_withSeed(s3, seed) == XXH_OK);
        CHECK(XXH3_128bits_update(s3, data, size / 2) == XXH_OK);
        CHECK(XXH3_128bits_update(s3, data + size / 2, size - size / 2) == XXH_OK);
        XXH128_hash_t digest = XXH3_128bits_digest(s3);
        CHECK(XXH128_isEqual(digest, XXH3_128bits_withSeed(data, size, seed)));
        XXH128_canonical_t canonical;
        XXH128_canonicalFromHash(&canonical, digest);
        CHECK(XXH128_isEqual(XXH128_hashFromCanonical(&canonical), digest));
    }
    CHECK(XXH32_freeState(s32) == XXH_OK);
    CHECK(XXH64_freeState(s64) == XXH_OK);
    CHECK(XXH3_freeState(s3) == XXH_OK);
    return 0;
}

static int roundtrip(const unsigned char *data, int n)
{
    char compressed[LZ4_COMPRESSBOUND(DATA_SIZE)], external[LZ4_COMPRESSBOUND(DATA_SIZE)];
    unsigned char guarded[DATA_SIZE + 2];
    LZ4_stream_t work;
    memset(guarded, 0xA5, sizeof(guarded));
    int cap = LZ4_compressBound(n);
    CHECK(cap > 0 && cap <= (int)sizeof(compressed));
    int written = LZ4_compress_default((const char *)data, compressed, n, cap);
    CHECK(written > 0);
    CHECK(LZ4_initStream(&work, sizeof(work)) != NULL);
    int other = LZ4_compress_fast_extState(&work, (const char *)data, external, n, cap, 1);
    CHECK(other == written && memcmp(compressed, external, written) == 0);
    CHECK(LZ4_decompress_safe(compressed, (char *)guarded + 1, written, n) == n);
    CHECK(memcmp(data, guarded + 1, n) == 0);
    CHECK(guarded[0] == 0xA5 && guarded[n + 1] == 0xA5);
    if (n > 0) {
        memset(guarded, 0xA5, sizeof(guarded));
        CHECK(LZ4_decompress_safe(compressed, (char *)guarded + 1, written, n - 1) < 0);
        CHECK(guarded[0] == 0xA5 && guarded[n] == 0xA5);
        CHECK(LZ4_decompress_safe(compressed, (char *)guarded + 1, written - 1, n) < 0);
        CHECK(guarded[0] == 0xA5 && guarded[n + 1] == 0xA5);
    }
    return 0;
}

static int test_lz4_dictionary(const unsigned char *data)
{
    LZ4_stream_t encode;
    LZ4_streamDecode_t decode;
    char compressed[LZ4_COMPRESSBOUND(DATA_SIZE)];
    unsigned char decoded[DATA_SIZE];
    CHECK(LZ4_initStream(&encode, sizeof(encode)) != NULL);
    for (int repeat = 0; repeat < 2; ++repeat) {
        LZ4_resetStream(&encode);
        CHECK(LZ4_loadDict(&encode, (const char *)data, DATA_SIZE) == DATA_SIZE);
        int written = LZ4_compress_fast_continue(&encode, (const char *)data, compressed,
                                                 DATA_SIZE, (int)sizeof(compressed), 1);
        CHECK(written > 0);
        CHECK(LZ4_setStreamDecode(&decode, (const char *)data, DATA_SIZE) == 1);
        CHECK(LZ4_decompress_safe_continue(&decode, compressed, (char *)decoded,
                                            written, DATA_SIZE) == DATA_SIZE);
        CHECK(memcmp(data, decoded, DATA_SIZE) == 0);
    }
    const char invalid[] = {(char)0x00, (char)0x01, (char)0x00};
    CHECK(LZ4_decompress_safe(invalid, (char *)decoded, sizeof(invalid), DATA_SIZE) < 0);
    return 0;
}

int main(void)
{
    unsigned char noisy[DATA_SIZE + 1], repeated[DATA_SIZE + 1];
    fill_noise(noisy, sizeof(noisy));
    for (size_t i = 0; i < sizeof(repeated); ++i) repeated[i] = (unsigned char)(i % 7);
    CHECK(LZ4_versionNumber() == LZ4_VERSION_NUMBER);
    CHECK(LZ4_sizeofState() == (int)sizeof(LZ4_stream_t));
    CHECK(LZ4_sizeofStreamState() == (int)sizeof(LZ4_stream_t));
    CHECK(LZ4_sizeofStreamState() == LZ4_STREAM_MINSIZE);
    const int lengths[] = {0, 1, 3, 15, 16, 255, 256, 4095, DATA_SIZE};
    for (size_t i = 0; i < sizeof(lengths)/sizeof(lengths[0]); ++i) {
        CHECK(roundtrip(noisy + 1, lengths[i]) == 0);
        CHECK(roundtrip(repeated + 1, lengths[i]) == 0);
    }
    CHECK(test_hashes(noisy + 1, DATA_SIZE) == 0);
    CHECK(test_lz4_dictionary(noisy + 1) == 0);
    printf("Codec parity: LZ4 %s; XXH %d; 18 roundtrips; bounds, dictionary reset, hash vectors/streaming passed.\n",
           LZ4_versionString(), XXH_versionNumber());
    printf("ABI size/align: LZ4_stream_t=%zu/%zu decode=%zu/%zu; XXH32=%zu/%zu XXH64=%zu/%zu XXH3=%zu/%zu\n",
           sizeof(LZ4_stream_t), (size_t)__alignof(LZ4_stream_t), sizeof(LZ4_streamDecode_t), (size_t)__alignof(LZ4_streamDecode_t),
           sizeof(XXH32_state_t), (size_t)__alignof(XXH32_state_t), sizeof(XXH64_state_t), (size_t)__alignof(XXH64_state_t),
           sizeof(XXH3_state_t), (size_t)__alignof(XXH3_state_t));
    return 0;
}
