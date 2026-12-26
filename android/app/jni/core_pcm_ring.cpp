#include "android_pcm_ring.h"
#include <cstring>

void PcmRingFill(PcmRing &ring, unsigned char *out, int bytes)
{
    if (!out || !ring.valid()) return;
    while (bytes > 0)
    {
        // An exact boundary stays pending until the next read. Refill sees the old page.
        if (ring.used == ring.size)
        {
            ring.refill();
            ring.used = 0;
            if (++ring.current == ring.count) ring.current = 0;
        }
        int const available = ring.size - ring.used;
        int const n = bytes < available ? bytes : available;
        std::memcpy(out, ring.buffer + ring.current * ring.size + ring.used, n);
        out += n;
        ring.used += n;
        bytes -= n;
    }
}
