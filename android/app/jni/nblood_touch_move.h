#pragma once
#include <algorithm>
#include <cmath>

namespace NBloodTouchMove {
enum Direction : unsigned { Left=1, Right=2, Back=4, Forward=8 };
inline unsigned legacyDirections(float side, float forward)
{
    int const x = std::lround(side * 100), y = std::lround(forward * 100);
    return (x < -15 ? Left : 0u) | (x > 15 ? Right : 0u)
         | (y < -15 ? Back : 0u) | (y > 15 ? Forward : 0u);
}
struct Movement { int forward, strafe; };
inline Movement mix(int nativeForward, int nativeStrafe, float side, float forward, bool run)
{
    int const keyMove = (1 + int(run)) << 10; // Native NBlood ctrlGetInput.
    return {std::clamp(nativeForward + int(std::lrintf(keyMove * forward)), -2048, 2048),
            std::clamp(nativeStrafe - int(std::lrintf(keyMove * side)), -2048, 2048)};
}
}
