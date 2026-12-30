#pragma once
#include <cmath>
#include <stdint.h>
#include <limits>

namespace polymer_yax_visibility
{
struct Vertex { float x,y,z; };

// Same Build-to-Polymer conversion used by polymer_updatesector.
static inline Vertex fromBuild(int32_t x,int32_t y,int32_t z)
{
    return {float(y), -float(z)*(1.f/16.f), -float(x)};
}

// Same five-plane rule as polymer_planeinfrustum: reject only if every
// vertex is outside one common plane. A stale sector can be evaluated from
// current map vertices without rebuilding renderer caches or lighting.
// Nonfinite/unknown geometry is never evidence for excluding a room.
template<typename Reader>
static inline bool currentPlaneVisible(int count,const float *frustum,Reader vertex)
{
    if (count < 3 || !frustum) return true;
    unsigned outside = 31;
    for (int j = count-1; j >= 0; --j)
    {
        auto const v = vertex(j);
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) return true;
        unsigned remaining = outside;
        for (int i=4; i>=0; --i)
        {
            if (!(outside & (1u<<i))) continue;
            auto const *f=frustum+4*i;
            float const d=f[0]*v.x+f[1]*v.y+f[2]*v.z+f[3];
            if (!std::isfinite(d)) return true;
            // Three products and three additions in the legacy FP32 plane
            // expression (or fewer rounded operations under FMA contraction).
            // Eight FLT_EPSILON times the sum of term magnitudes, plus an
            // absolute subnormal allowance, conservatively exceeds gamma_6.
            // Reject only when sign is robust to those roundings. The sum
            // uses doubles so finite float operands cannot overflow it.
            double const magnitudes=std::fabs(double(f[0])*v.x)+std::fabs(double(f[1])*v.y)
                                  +std::fabs(double(f[2])*v.z)+std::fabs(double(f[3]));
            double const error=8.*std::numeric_limits<float>::epsilon()*magnitudes
                              +8.*std::numeric_limits<float>::denorm_min();
            if (!(double(d)<-error)) remaining &= ~(1u<<i);
        }
        outside=remaining;
        if (!outside) return true;
    }
    return false;
}
}
