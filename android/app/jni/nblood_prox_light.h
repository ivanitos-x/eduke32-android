#pragma once
#include <stdint.h>

// Inferred from the original Blood ART 3444..3448 green LED pixels.
// Only exact resident original frames use these values; replacement art keeps
// its previous light behavior and never triggers extra tile I/O.
inline int NBloodOriginalProxRange(int frame, uint32_t crc)
{
    constexpr uint32_t original[] = { 0xc06f45fb, 0x80a47683, 0xd815fa88, 0x1be4c18b, 0xfa3d7714 };
    constexpr int range[] = { 1024, 888, 738, 738, 888 };
    unsigned const index = unsigned(frame - 3444);
    return index < 5 && crc == original[index] ? range[index] : -1;
}
__attribute__((visibility("hidden"))) int NBloodAnimationOffsetAtClock(int tile, int key, int frameClock);
