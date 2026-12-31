#pragma once
#include <algorithm>
#include <cmath>

// Only the physical mouse sensitivity rows use these discrete values.
// Redneck retains the legacy fractional minimum (0.1), then integer steps.
namespace AndroidMouseSensitivity
{
inline float snap(float value, float lo, float hi)
{
    if (!std::isfinite(value)) return lo;
    value=std::clamp(value,lo,hi);
    float const first=std::ceil(lo);
    if (lo<first && value < (lo+first)*0.5f) return lo;
    return std::clamp(std::floor(value+0.5f),first,hi);
}
inline float step(float value,float lo,float hi,int direction)
{
    if (!std::isfinite(value) || value<lo) return lo;
    if (value>hi) return hi;
    if (direction<0)
    {
        float const lower=std::ceil(value)-1.f;
        return lower<std::ceil(lo) ? lo : std::clamp(lower,lo,hi);
    }
    if (direction>0)
        return std::clamp(std::floor(value)+1.f,lo,hi);
    return value;
}
inline float cursorValue(float value,float lo,float hi)
{
    return std::isfinite(value) ? std::clamp(value,lo,hi) : lo;
}
inline bool fractionalEndpoint(float value,float lo)
{
    return value==lo && lo!=std::floor(lo);
}
}
