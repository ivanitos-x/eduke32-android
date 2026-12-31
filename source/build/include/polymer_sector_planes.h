#pragma once
#include <cstdint>

namespace polymer_sector_planes
{
constexpr bool coincident(int32_t ceilingz, int32_t floorz,
                         uint16_t ceilingstat, uint16_t floorstat,
                         int16_t ceilingheinum, int16_t floorheinum)
{
    // Build slopes are referred to the sector's first wall; bit 2
    // enables heinum, otherwise it is not part of plane geometry.
    return ceilingz == floorz &&
        ((ceilingstat & 2) ? ceilingheinum : 0) ==
        ((floorstat & 2) ? floorheinum : 0);
}
// Raw heinum is already compared by the sector update gate. For unchanged
// nonzero heinum, toggling the enable bit changes the world geometry.
constexpr bool slopeActivationChanged(uint16_t currentStat, uint16_t cachedStat,
                                      int16_t heinum)
{
    return heinum != 0 && ((currentStat ^ cachedStat) & 2) != 0;
}
}
