// Ogg direct CRC from libogg 1.3.4 (Xiph.Org Foundation).
// See minivorbis.h for license and the reference table generator.
#include "android_ogg_crc.h"

namespace {
struct CrcTable
{
    uint32_t values[8][256]{};

    constexpr CrcTable()
    {
        for (uint32_t i = 0; i < 256; ++i)
        {
            uint32_t crc = i << 24;
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc << 1) ^ ((crc >> 31) ? 0x04c11db7u : 0u);
            values[0][i] = crc;
        }
        for (int row = 1; row < 8; ++row)
            for (int i = 0; i < 256; ++i)
            {
                uint32_t const prev = values[row-1][i];
                values[row][i] = values[0][prev >> 24] ^ (prev << 8);
            }
    }
};

constexpr CrcTable table;
constexpr auto &crc_lookup = table.values;

static uint32_t update(uint32_t crc, const unsigned char *buffer, int size){
  while (size>=8){
    crc^=((uint32_t)buffer[0]<<24)|((uint32_t)buffer[1]<<16)|((uint32_t)buffer[2]<<8)|((uint32_t)buffer[3]);

    crc=crc_lookup[7][ crc>>24      ]^crc_lookup[6][(crc>>16)&0xFF]^
        crc_lookup[5][(crc>> 8)&0xFF]^crc_lookup[4][ crc     &0xFF]^
        crc_lookup[3][buffer[4]     ]^crc_lookup[2][buffer[5]     ]^
        crc_lookup[1][buffer[6]     ]^crc_lookup[0][buffer[7]     ];

    buffer+=8;
    size-=8;
  }

  while (size--)
    crc=(crc<<8)^crc_lookup[0][((crc >> 24)&0xff)^*buffer++];
  return crc;
}

}

uint32_t AndroidOgg_page_crc(const unsigned char *header, int headerBytes,
                             const unsigned char *body, int bodyBytes)
{
    if (!header || headerBytes < 0 || bodyBytes < 0 || (!body && bodyBytes)) return 0;
    return update(update(0, header, headerBytes), body, bodyBytes);
}
