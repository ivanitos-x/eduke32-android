#include "build.h"
#include "hightile.h"
#include "xxhash_config.h"
#include "android_texture_cache_policy.h"

static_assert(sizeof(texcacheheader) == 20 && offsetof(texcacheheader, xdim) == 4 &&
              offsetof(texcacheheader, quality) == 16);

extern "C" const char *EDukeTextureCacheKey(char *outbuf, const char *filename,
    const int32_t len, const int32_t dameth, const char effect, uint8_t seed)
{
    // Assert that BMAX_PATH is a multiple of 4 so that struct texcacheid_t
    // gets no padding inserted by the compiler.
    EDUKE32_STATIC_ASSERT((BMAX_PATH & 3) == 0);

    struct texcacheid_t {
        int32_t len, method;
        char effect, name[BMAX_PATH+3];  // +3: pad to a multiple of 4
    } id = { len, dameth, effect, "" };

    EDUKE32_STATIC_ASSERT((sizeof(struct texcacheid_t) & 3) == 0);

    size_t const fnlen = Bstrlen(filename);

    Bstrcpy(id.name, filename);
    Bsprintf(outbuf, "%08" PRIx64, XXH3_64bits_withSeed((uint8_t *)&id, offsetof(struct texcacheid_t, name) + fnlen, seed));

    return outbuf;
}
extern "C" int32_t EDukeTextureCacheHeaderPolicy(texcachehead_t *head,
    const char magic[4], int32_t model, int32_t downsize, int32_t compression,
    int32_t maxsize, bool npot)
{
    if (Bmemcmp(head->magic, magic, 4))
        return 1;

    // native (little-endian) -> internal
    head->xdim    = B_LITTLE32(head->xdim);
    head->ydim    = B_LITTLE32(head->ydim);
    head->flags   = B_LITTLE32(head->flags);
    head->quality = B_LITTLE32(head->quality);

    if (model && head->quality != downsize)
        return 2;
    if ((head->flags & CACHEAD_COMPRESSED) && compression != 2)
        return 3;
    if (!(head->flags & CACHEAD_COMPRESSED) && compression == 2)
        return 4;

    // handle nodownsize
    if (!model && !(head->flags & CACHEAD_NODOWNSIZE) && head->quality != downsize)
        return -2;

    if (maxsize && (head->xdim > (1<<maxsize) || head->ydim > (1<<maxsize)))
        return 5;
    if (!npot && (head->flags & CACHEAD_NONPOW2))
        return 6;

    return -1;
}
