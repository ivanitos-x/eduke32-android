#pragma once

#include "polymer_portal_aperture.h"

namespace portal_aperture
{
// Mirrors Polymer updatesector/updatewall geometry for ordinary two-sided
// walls. The adapter must validate reciprocal wall endpoints/sector ranges,
// reject uncertain parallax/masked walls, and compare against fresh mask
// geometry before treating the prediction as evidence.
struct BuildEndpoint
{
    std::int32_t x, y, currentCeiling, currentFloor, nextCeiling, nextFloor;
};

struct WorldPoint { float x,y,z; };

inline WorldPoint world(BuildEndpoint const &p, std::int32_t z)
{
    return {float(p.y), -float(z)*(1.f/16.f), -float(p.x)};
}

inline void reconstructMask(BuildEndpoint const &a, BuildEndpoint const &b,
                            WorldPoint (&quad)[4])
{
    // Same endpoint choice as polymer_updatewall(), not individually clamped
    // slope intersections. Its selected whole edge encloses the geometric
    // opening even when the current and next slopes cross along this wall.
    bool const under = world(a,a.currentFloor).y < world(a,a.nextFloor).y ||
                       world(b,b.currentFloor).y < world(b,b.nextFloor).y;
    bool const over = world(a,a.currentCeiling).y > world(a,a.nextCeiling).y ||
                      world(b,b.currentCeiling).y > world(b,b.nextCeiling).y;
    quad[0]=world(a,under ? a.nextFloor : a.currentFloor);
    quad[1]=world(b,under ? b.nextFloor : b.currentFloor);
    quad[2]=world(b,over ? b.nextCeiling : b.currentCeiling);
    quad[3]=world(a,over ? a.nextCeiling : a.currentCeiling);
}

// Actual GL column-major modelview and projection, as captured after all
// perspective/shear/view rotations. For the diagnostic conservatively bound
// conventional FP32 matrix and vertex products. Nonfinite, overflowing,
// near-plane or unknown shader precision remains a fail-open adapter case.
// This is a CPU numerical envelope, not a device precision certification.
struct ViewTransform
{
    double m[16]{}, error[16]{};
    bool valid = true;
    static constexpr double round = 32.*std::numeric_limits<float>::epsilon();
    static constexpr double tiny = 32.*std::numeric_limits<float>::min();

    ViewTransform(const float (&model)[16], const float (&projection)[16])
    {
        for (int col=0;col<4;++col)
            for (int row=0;row<4;++row)
            {
                double value=0., magnitude=0.;
                for(int k=0;k<4;++k)
                {
                    double const term=double(projection[4*k+row])*model[4*col+k];
                    value+=term;
                    magnitude+=std::abs(term);
                }
                int const i=4*col+row;
                m[i]=value;
                error[i]=round*magnitude+tiny;
                if (!std::isfinite(value) || !std::isfinite(magnitude) ||
                    magnitude>=double(std::numeric_limits<float>::max())/2.)
                    valid=false;
            }
    }

    ClipPoint point(WorldPoint const &p) const
    {
        if (!valid || !std::isfinite(p.x) || !std::isfinite(p.y) ||
            !std::isfinite(p.z))
            return {0.,0.,0.,0.,0.}; // project() will return full
        double const v[4]={p.x,p.y,p.z,1.};
        double c[4]{}, worst=0.;
        for (int row=0;row<4;++row)
        {
            double magnitude=0., inherited=0.;
            for (int k=0;k<4;++k)
            {
                c[row]+=m[4*k+row]*v[k];
                magnitude+=std::abs(m[4*k+row]*v[k]);
                inherited+=error[4*k+row]*std::abs(v[k]);
            }
            double const e=inherited+round*(magnitude+inherited)+tiny;
            if (!std::isfinite(c[row]) || !std::isfinite(e) ||
                (magnitude+inherited)>=double(std::numeric_limits<float>::max())/2.)
                return {0.,0.,0.,0.,0.};
            worst=upper(worst,e);
        }
        return {c[0],c[1],c[2],c[3],worst};
    }

    Bounds aperture(WorldPoint const (&quad)[4],double margin=.004) const
    {
        ClipPoint points[4];
        for (int i=0;i<4;++i) points[i]=point(quad[i]);
        return project(points,4,margin);
    }
};
} // namespace portal_aperture
