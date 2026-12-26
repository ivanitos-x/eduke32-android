#pragma once
#include <stdint.h>

// Header checksum bytes must already be zeroed by the local Ogg wrapper.
extern "C" uint32_t AndroidOgg_page_crc(const unsigned char *header, int headerBytes,
                                        const unsigned char *body, int bodyBytes);
