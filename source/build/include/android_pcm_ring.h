#pragma once
#include <climits>
#include <type_traits>

// Each SDL driver owns its cursor and borrows the mixer's contiguous byte buffer.
struct PcmRing
{
    char *buffer;
    int size, count, current, used;
    void (*refill)();

    bool valid() const
    {
        return buffer && refill && size > 0 && count > 0 && count <= INT_MAX / size
            && unsigned(current) < unsigned(count) && unsigned(used) <= unsigned(size);
    }
};

static_assert(std::is_trivial_v<PcmRing> && std::is_standard_layout_v<PcmRing>);
void PcmRingFill(PcmRing &ring, unsigned char *out, int bytes);
