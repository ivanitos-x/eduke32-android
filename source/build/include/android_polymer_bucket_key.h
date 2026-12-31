#pragma once
#include <stdint.h>

// The two material-key fields are int16_t and char, so decimal magnitude
// never exceeds 32768. Preserve the original "%d_%d" string byte-for-byte,
// including signed-char builds, and leave the hash/table lifetime untouched.
static inline char *AndroidPolymerWriteBucketDecimal(char *out, int16_t value)
{
    unsigned magnitude = value < 0 ? unsigned(-value) : unsigned(value);
    if (value < 0) *out++ = '-';
    unsigned const digits = 1u + (magnitude >= 10u) + (magnitude >= 100u)
                               + (magnitude >= 1000u) + (magnitude >= 10000u);
    char *const end = out + digits;
    char *pos = end;
    do
    {
        *--pos = char('0' + magnitude % 10u);
        magnitude /= 10u;
    } while (pos != out);
    return end;
}

static inline void AndroidPolymerBucketKey(char (&out)[16], int16_t tile, char palette)
{
    char *pos = AndroidPolymerWriteBucketDecimal(out, tile);
    *pos++ = '_';
    pos = AndroidPolymerWriteBucketDecimal(pos, int16_t(palette));
    *pos = '\0';
}
