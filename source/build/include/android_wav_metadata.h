#pragma once
#include <stdint.h>
struct AndroidWavMetadata { uint32_t formatSize, dataSize, samplesPerSec; uint16_t channels, bits; };
extern "C" bool AndroidWavParseMetadata(const void *bytes, uint32_t length, AndroidWavMetadata *out);
