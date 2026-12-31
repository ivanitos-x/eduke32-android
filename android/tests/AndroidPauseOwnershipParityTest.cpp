#include "android_pause_ownership.h"
#include <array>
#include <cassert>
#include <climits>
#include <cstdio>
#include <vector>

struct State {
    int owned;
    int16_t gamePause;
    bool mutateClose, mutateSound;
    std::vector<int> trace;
};
static State *active;
static void performanceClose() {
    active->trace.push_back(10);
    if (active->mutateClose) active->gamePause = -7;
}
static void sound(bool paused) {
    active->trace.push_back(paused ? 21 : 20);
    if (active->mutateSound) active->gamePause = 9;
}
static void music(bool paused) { active->trace.push_back(paused ? 31 : 30); }

// Exact original Duke/RR routine.
static void original(int paused, State &s)
{
    if (paused) performanceClose();
    if (paused && !s.owned && !s.gamePause)
    {
        s.gamePause = 1;
        s.owned = 1;
    }
    else if (!paused && s.owned)
    {
        s.gamePause = 0;
        s.owned = 0;
    }
    int const shouldPause = s.gamePause != 0;
    sound(shouldPause);
    music(shouldPause);
}
static void compare(int paused, State &old, State &next)
{
    active = &old; original(paused, old);
    active = &next;
    AndroidPauseOwnership::apply(paused, next.owned, next.gamePause, performanceClose, sound, music);
    assert(old.owned == next.owned);
    assert(old.gamePause == next.gamePause);
    assert(old.trace == next.trace);
    old.trace.clear(); next.trace.clear();
}
int main()
{
    constexpr std::array<int, 6> events{0,1,2,-1,INT_MIN,INT_MAX};
    constexpr std::array<int, 4> owners{0,1,2,-1};
    unsigned long long checks = 0;
    // Every representable game pause flag, including non-boolean values.
    for (int flag = INT16_MIN; flag <= INT16_MAX; ++flag)
        for (int owner : owners)
            for (int event : events)
            {
                State old{owner, static_cast<int16_t>(flag), false, false, {}}, next = old;
                compare(event, old, next);
                ++checks;
            }
    // Repeated lifecycle events and user toggles, also assert that callbacks
    // can observe/modify state without changing the original ordering semantics.
    constexpr std::array<int16_t, 5> userFlags{0,1,2,-1,INT16_MAX};
    for (int owner : owners)
        for (int16_t flag : userFlags)
            for (int mask=0; mask<4; ++mask)
                for (unsigned trace=0; trace<46656; ++trace)
                {
                    State old{owner, flag, bool(mask&1), bool(mask&2), {}}, next = old;
                    unsigned code=trace;
                    for (int step=0; step<6; ++step)
                    {
                        unsigned n=code%6; code/=6;
                        if (n>=4) {
                            old.gamePause=next.gamePause=userFlags[(step+n)%userFlags.size()];
                        } else {
                            compare(events[n], old, next);
                            ++checks;
                        }
                    }
                }
    printf("PASS %llu pause ownership transitions and callback-order traces\n", checks);
}
