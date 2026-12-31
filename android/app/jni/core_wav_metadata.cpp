#include "android_wav_metadata.h"
#include <cstring>
#include <climits>
namespace {
uint32_t le16(const uint8_t *p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8); }
uint32_t le32(const uint8_t *p) { return le16(p) | (le16(p+2) << 16); }
}
extern "C" bool AndroidWavParseMetadata(const void *bytes, uint32_t length, AndroidWavMetadata *out)
{
    if (!bytes || !out || length < 44) return false;
    const auto *p = static_cast<const uint8_t *>(bytes);
    if (memcmp(p,"RIFF",4) || memcmp(p+8,"WAVEfmt ",8)) return false;
    const uint32_t format = le32(p+16);
    if (format < 16 || format > length-28) return false;
    const uint16_t channels = le16(p+22), bits = le16(p+34);
    if (le16(p+20)!=1 || (channels!=1 && channels!=2) || (bits!=8 && bits!=16)) return false;
    if (memcmp(p+20+format,"data",4)) return false;
    const uint32_t size=le32(p+24+format);
    if (size>length-28-format || size>INT_MAX) return false;
    *out={format,size,le32(p+24),channels,bits};
    return true;
}
