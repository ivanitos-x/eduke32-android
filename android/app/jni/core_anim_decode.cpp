#include "compat.h"
#include "anim_decode.inc"

extern "C" void EDukeDecodeAnmFrame(uint8_t *source, uint8_t *dest)
{
    decodeframe(source, dest);
}
