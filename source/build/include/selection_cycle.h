#pragma once

// The caller owns its IDs, successors, eligibility and final selection.
// A full trip includes the origin unless the caller limits the visit count.
namespace selection_cycle
{
constexpr int none = -1;

template <class Advance, class Eligible>
static inline int find(int origin, int visits, Advance advance, Eligible eligible)
{
    int candidate = origin;
    for (int i = 0; i < visits; ++i)
    {
        candidate = advance(candidate);
        if (eligible(candidate)) return candidate;
        if (candidate == origin) break;
    }
    return none;
}

// A missing ID returns N so the game can choose its entry point.
template <unsigned N>
static inline int indexOf(int const (&ids)[N], int id)
{
    for (int i = 0; i < int(N); ++i)
        if (ids[i] == id) return i;
    return int(N);
}

template <unsigned N, class Eligible>
static inline int ordered(int const (&ids)[N], int originIndex, int direction, int visits, Eligible eligible)
{
    int const index = find(originIndex, visits,
        [direction](int i) { return (i + direction + int(N)) % int(N); },
        [&](int i) { return eligible(ids[i]); });
    return index == none ? none : ids[index];
}
}
