#pragma once
#include <stdint.h>

struct texcachehead_t;

// Cache identity uses the existing native byte layout and XXH3 seed. The
// output may alias the filename (indexed ART cache does this).
extern "C" const char *EDukeTextureCacheKey(char *outbuf, const char *filename,
    int32_t len, int32_t method, char effect, uint8_t seed);

// On a matching magic, decode all header fields even on policy rejection.
// Return -1 for acceptance, -2 for a silent cache miss, or the original
// texture-cache diagnostic code (1..6). Caller owns the file cursor/logging.
extern "C" int32_t EDukeTextureCacheHeaderPolicy(texcachehead_t *head,
    const char magic[4], int32_t model, int32_t downsize, int32_t compression,
    int32_t maxsize, bool npot);
